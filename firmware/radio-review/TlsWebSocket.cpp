#include "device/WebSocketUpgrade.hpp"
#include "device/WebSocketFrames.hpp"
#include "device/CertificateTime.hpp"
#include "NetworkDiagnostics.hpp"
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/base64.h>
#include <psa/crypto.h>
#include <cerrno>
#include <fcntl.h>
#include <cstring>

extern "C" bool koko_tls_date_review(mbedtls_ssl_config*,koko::device::CertificateClock*);
extern "C" bool koko_radio_has_ip();
namespace {
using namespace koko::device;
using koko::radio::WssStage;
using koko::radio::diagnostics;
uint64_t nowMs(){return static_cast<uint64_t>(esp_timer_get_time())/1000;}
void yieldOnce(){vTaskDelay(1);}
void wipe(void* p,size_t n){auto* b=static_cast<volatile unsigned char*>(p);while(n--) *b++=0;}
bool retry(int rc){return rc==MBEDTLS_ERR_SSL_WANT_READ||rc==MBEDTLS_ERR_SSL_WANT_WRITE;}
int sendBio(void* p,const unsigned char* b,size_t n){
    int rc=send(*static_cast<int*>(p),b,n,0);
    if(rc>=0)return rc;
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?MBEDTLS_ERR_SSL_WANT_WRITE:MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
int recvBio(void* p,unsigned char* b,size_t n){
    int rc=recv(*static_cast<int*>(p),b,n,0);
    if(rc>=0)return rc;
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?MBEDTLS_ERR_SSL_WANT_READ:MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
// One worker owns all state. No connection initiated by setup/loop.
class Channel {
public:
    bool open(const std::array<unsigned char,4>& ip,unsigned port,std::string_view token,
              const unsigned char* ca,size_t caLen,CertificateClock clock) {
        reset();
        uint64_t low,high;
        if(!koko_radio_has_ip()||!ws::privateV4(ip)||!port||port>65535||!ws::tokenValid(token)||
           !ca||!caLen||caLen>8192||!clock.bounds(nowMs(),low,high)) return fail(WssStage::input);
        clock_=clock;
        mbedtls_ssl_init(&ssl_);mbedtls_ssl_config_init(&config_);mbedtls_x509_crt_init(&ca_);
        initialized_=true;
        // A DER private CA only. No global trust, session resumption, or insecure fallback.
        int rc=psa_crypto_init();
        if(rc!=PSA_SUCCESS)return fail(WssStage::psa,rc);
        rc=mbedtls_x509_crt_parse_der(&ca_,ca,caLen);
        if(rc!=0)return fail(WssStage::ca,rc);
        rc=mbedtls_ssl_config_defaults(&config_,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_STREAM,MBEDTLS_SSL_PRESET_DEFAULT);
        if(rc!=0)return fail(WssStage::config,rc);
        mbedtls_ssl_conf_ca_chain(&config_,&ca_,nullptr);
        mbedtls_ssl_conf_min_tls_version(&config_,MBEDTLS_SSL_VERSION_TLS1_2);
        if(!koko_tls_date_review(&config_,&clock_))return fail(WssStage::clock);
        rc=mbedtls_ssl_setup(&ssl_,&config_);
        if(rc!=0)return fail(WssStage::setup,rc);
        rc=mbedtls_ssl_set_hostname(&ssl_,"koko-gateway.local");
        if(rc!=0)return fail(WssStage::hostname,rc);
        fd_=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(fd_<0)return fail(WssStage::socket,errno);
        if(fcntl(fd_,F_SETFL,O_NONBLOCK)<0)return fail(WssStage::nonblock,errno);
        sockaddr_in address{}; address.sin_family=AF_INET;
        address.sin_port=htons(static_cast<uint16_t>(port));
        std::memcpy(&address.sin_addr.s_addr,ip.data(),4);
        rc=connect(fd_,reinterpret_cast<sockaddr*>(&address),sizeof address);
        const auto end=nowMs()+5000;
        if(rc<0){
            if(errno!=EINPROGRESS&&errno!=EWOULDBLOCK)return fail(WssStage::connect,errno);
            for(;;){
                if(nowMs()>=end)return fail(WssStage::connectTimeout);
                fd_set set; FD_ZERO(&set); FD_SET(fd_,&set); timeval tv{0,20000};
                rc=select(fd_+1,nullptr,&set,nullptr,&tv);
                if(rc<0&&errno!=EINTR)return fail(WssStage::select,errno);
                if(rc>0){int error=0;socklen_t len=sizeof error;
                    if(getsockopt(fd_,SOL_SOCKET,SO_ERROR,&error,&len)<0)return fail(WssStage::socketError,errno);
                    if(error)return fail(WssStage::socketError,error);
                    break;}
            }
        }
        diagnostics.tcpOk.fetch_add(1);
        mbedtls_ssl_set_bio(&ssl_,&fd_,sendBio,recvBio,nullptr);
        do{if(nowMs()>=end)return fail(WssStage::handshakeTimeout);rc=mbedtls_ssl_handshake(&ssl_);if(retry(rc))yieldOnce();}while(retry(rc));
        const auto flags=mbedtls_ssl_get_verify_result(&ssl_);
        if(rc)return fail(WssStage::handshake,rc,flags);
        if(flags!=0)return fail(WssStage::verify,0,flags);
        diagnostics.tlsOk.fetch_add(1);
        if(!upgrade(port,token)){reset();return false;}
        diagnostics.wsOk.fetch_add(1);
        diagnostics.report(WssStage::open);
        active_=true;return true;
    }
    void reset(){
        active_=false;receiver_=ws::Receiver{};
        if(fd_>=0){::close(fd_);fd_=-1;}
        if(initialized_){mbedtls_ssl_free(&ssl_);mbedtls_ssl_config_free(&config_);mbedtls_x509_crt_free(&ca_);initialized_=false;}
        clock_={};
    }
    bool sendFrame(ws::Kind kind,std::string_view data){
        if(!active_)return false;
        if(!sendRaw(kind,data))return fail(WssStage::send);
        return true;
    }
    // Called regularly by the single network worker; no device session or renderer
    // state accessed here. A callback must not re-enter this Channel.
    bool poll(bool (*receive)(std::string_view)){
        uint64_t low,high;
        if(!active_||!receive||!koko_radio_has_ip()||!clock_.bounds(nowMs(),low,high))return fail(WssStage::pollState);
        int n=mbedtls_ssl_read(&ssl_,buffer_.data(),buffer_.size());
        if(retry(n))return true;
        if(n<=0)return fail(WssStage::pollRead,n);
        const bool ok=receiver_.feed({reinterpret_cast<char*>(buffer_.data()),static_cast<size_t>(n)},
            [&](ws::Kind kind,std::string_view data){
                if(kind==ws::Kind::text)return receive(data);
                if(kind==ws::Kind::ping)return sendRaw(ws::Kind::pong,data);
                if(kind==ws::Kind::close){sendRaw(ws::Kind::close,data);return false;}
                return true;
            });
        if(!ok)return fail(WssStage::frame);
        return true;
    }
private:
    bool sendRaw(ws::Kind kind,std::string_view data){
        std::array<uint8_t,4> mask{};
        return psa_generate_random(mask.data(),mask.size())==PSA_SUCCESS&&ws::encode(kind,data,mask,frame_)&&
            writeAll(frame_.bytes.data(),frame_.size,nowMs()+500);
    }
    bool fail(WssStage stage,int code=0,std::uint32_t flags=0){diagnostics.report(stage,code,flags);reset();return false;}
    bool upgradeFailure(WssStage stage,int code=0){diagnostics.report(stage,code);return false;}
    bool writeAll(const char* data,size_t n,uint64_t end){
        while(n){if(nowMs()>=end)return false;
            int k=mbedtls_ssl_write(&ssl_,reinterpret_cast<const unsigned char*>(data),n);
            if(retry(k)){yieldOnce();continue;}if(k<=0)return false;data+=k;n-=static_cast<size_t>(k);}
        return true;
    }
    bool upgrade(unsigned port,std::string_view token){
        std::array<unsigned char,16> nonce{};
        std::array<unsigned char,25> key{};
        std::array<unsigned char,20> digest{};
        std::array<unsigned char,29> accept{};
        size_t len=0,hashLen=0;
        int rc=psa_generate_random(nonce.data(),nonce.size());
        if(rc!=PSA_SUCCESS)return upgradeFailure(WssStage::upgradeRandom,rc);
        rc=mbedtls_base64_encode(key.data(),key.size(),&len,nonce.data(),nonce.size());
        if(rc||len!=24)return upgradeFailure(WssStage::upgradeKey,rc);
        std::array<unsigned char,60> input{};
        std::memcpy(input.data(),key.data(),24);
        std::memcpy(input.data()+24,"258EAFA5-E914-47DA-95CA-C5AB0DC85B11",36);
        rc=psa_hash_compute(PSA_ALG_SHA_1,input.data(),input.size(),digest.data(),digest.size(),&hashLen);
        if(rc!=PSA_SUCCESS||hashLen!=20)return upgradeFailure(WssStage::upgradeHash,rc);
        rc=mbedtls_base64_encode(accept.data(),accept.size(),&len,digest.data(),digest.size());
        if(rc||len!=28)return upgradeFailure(WssStage::upgradeAccept,rc);
        std::array<char,512> request{};
        const bool formed=ws::upgradeRequest(request,port,token,{reinterpret_cast<char*>(key.data()),24},len);
        const auto end=nowMs()+2000;
        const bool sent=formed&&writeAll(request.data(),len,end);wipe(request.data(),request.size());
        if(!formed)return upgradeFailure(WssStage::upgradeRequest);
        if(!sent)return upgradeFailure(WssStage::upgradeWrite);
        // Read exactly through CRLFCRLF; any following TLS plaintext stays in SSL.
        size_t n=0;
        while(n<headers_.size()&&nowMs()<end){
            int rc=mbedtls_ssl_read(&ssl_,reinterpret_cast<unsigned char*>(headers_.data()+n),1);
            if(retry(rc)){yieldOnce();continue;}if(rc!=1)return upgradeFailure(WssStage::upgradeRead,rc);
            ++n;if(n>=4&&std::string_view(headers_.data()+n-4,4)=="\r\n\r\n"){
                if(ws::verifyUpgrade({headers_.data(),n},{reinterpret_cast<char*>(accept.data()),28}))return true;
                // Numeric HTTP status only, never headers or their values.
                int status=0;
                if(n>=12&&std::string_view(headers_.data(),9)=="HTTP/1.1 "){
                    for(unsigned i=9;i<12;++i){
                        if(headers_[i]<'0'||headers_[i]>'9'){status=0;break;}
                        status=status*10+headers_[i]-'0';
                    }
                }
                return upgradeFailure(WssStage::upgradeResponse,status);
            }
        }
        return upgradeFailure(WssStage::upgradeTimeout);
    }
    int fd_=-1;bool initialized_=false,active_=false;
    mbedtls_ssl_context ssl_{};mbedtls_ssl_config config_{};mbedtls_x509_crt ca_{};
    CertificateClock clock_{};
    ws::Receiver receiver_{};ws::Frame frame_{};
    std::array<unsigned char,1024> buffer_{};
    std::array<char,4096> headers_{};
};
Channel channel;
}
// Retained review entry points only; not reachable from setup, serial, or loop.
extern "C" bool koko_wss_open(const std::array<unsigned char,4>& ip,unsigned port,std::string_view token,
                              const unsigned char* ca,size_t len,koko::device::CertificateClock clock){
    return channel.open(ip,port,token,ca,len,clock);
}
extern "C" bool koko_wss_send(std::string_view text){return channel.sendFrame(koko::device::ws::Kind::text,text);}
extern "C" bool koko_wss_poll(bool (*receive)(std::string_view)){return channel.poll(receive);}
extern "C" void koko_wss_close(){channel.reset();}
