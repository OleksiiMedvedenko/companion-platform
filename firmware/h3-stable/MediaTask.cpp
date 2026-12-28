#include "StableTasks.hpp"
#include "ProvisionPacket.hpp"
#include "device/WebSocketUpgrade.hpp"
#include "h3-stable/MediaSocket.hpp"
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <mbedtls/base64.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>
#include <cerrno>
#include <fcntl.h>

extern "C" bool koko_tls_date_review(mbedtls_ssl_config*, koko::device::CertificateClock*);
extern "C" bool koko_radio_has_ip();

namespace koko::h3 {
radio::Diagnostics mediaDiagnostics;
std::atomic<unsigned> mediaHeapRefusals{0};

namespace {
using radio::WssStage;
std::atomic<bool> stopping{false}, quiesced{true};
std::uint64_t milliseconds() { return static_cast<std::uint64_t>(esp_timer_get_time()) / 1000; }
bool again(int rc) { return rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE; }
bool blocked() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
int sendBio(void* fd, const unsigned char* data, std::size_t size) {
    const int rc = send(*static_cast<int*>(fd), data, size, 0);
    return rc >= 0 ? rc : blocked() ? MBEDTLS_ERR_SSL_WANT_WRITE : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
int recvBio(void* fd, unsigned char* data, std::size_t size) {
    const int rc = recv(*static_cast<int*>(fd), data, size, 0);
    return rc >= 0 ? rc : blocked() ? MBEDTLS_ERR_SSL_WANT_READ : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}

// Same checks as Channel in TlsWebSocket.cpp: private CA only, TLS 1.2 or newer,
// fixed host name, required verification with the paired clock, bearer token.
// Kept separate so that the approved H2.13 source stays byte-identical.
class MediaTls {
public:
    explicit MediaTls(const radio::Provision& provision) : config_(provision) {
        // The Wi-Fi credentials belong to the network worker only.
        radio::wipeBytes(config_.ssid.data(), config_.ssid.size());
        radio::wipeBytes(config_.pass.data(), config_.pass.size());
    }
    void wipe() { close(); radio::wipeBytes(&config_, sizeof config_); }

    bool open() {
        std::uint64_t low, high;
        if (stopping.load() || !koko_radio_has_ip() || !device::ws::privateV4(config_.ip) || !device::ws::tokenValid(token()) ||
            !config_.clock.bounds(milliseconds(), low, high)) return fail(WssStage::input);
        constexpr auto internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
        if (!mediaHeapReady(heap_caps_get_free_size(internal), heap_caps_get_largest_free_block(internal))) {
            mediaHeapRefusals.fetch_add(1);
            return false;
        }
        mbedtls_ssl_init(&ssl_); mbedtls_ssl_config_init(&tls_); mbedtls_x509_crt_init(&ca_);
        initialized_ = true;
        int rc = psa_crypto_init();
        if (rc != PSA_SUCCESS) return fail(WssStage::psa, rc);
        if ((rc = mbedtls_x509_crt_parse_der(&ca_, config_.ca.data(), config_.caSize)) != 0) return fail(WssStage::ca, rc);
        rc = mbedtls_ssl_config_defaults(&tls_, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
        if (rc) return fail(WssStage::config, rc);
        mbedtls_ssl_conf_ca_chain(&tls_, &ca_, nullptr);
        mbedtls_ssl_conf_min_tls_version(&tls_, MBEDTLS_SSL_VERSION_TLS1_2);
        if (!koko_tls_date_review(&tls_, &config_.clock)) return fail(WssStage::clock);
        // An allocation failure ends here and frees everything again.
        if ((rc = mbedtls_ssl_setup(&ssl_, &tls_)) != 0) return fail(WssStage::setup, rc);
        if ((rc = mbedtls_ssl_set_hostname(&ssl_, "koko-gateway.local")) != 0) return fail(WssStage::hostname, rc);
        const auto end = milliseconds() + 5000;
        if (!dial(end)) return false;
        mediaDiagnostics.tcpOk.fetch_add(1);
        mbedtls_ssl_set_bio(&ssl_, &fd_, sendBio, recvBio, nullptr);
        while (again(rc = mbedtls_ssl_handshake(&ssl_))) {
            if (late(end)) return fail(WssStage::handshakeTimeout);
            yield();
        }
        const auto flags = mbedtls_ssl_get_verify_result(&ssl_);
        if (rc) return fail(WssStage::handshake, rc, flags);
        if (flags) return fail(WssStage::verify, 0, flags);
        mediaDiagnostics.tlsOk.fetch_add(1);
        if (!upgrade(milliseconds() + 2000)) { close(); return false; }
        mediaDiagnostics.wsOk.fetch_add(1);
        mediaDiagnostics.report(WssStage::open);
        return true;
    }
    void close() {
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
        if (initialized_) { mbedtls_ssl_free(&ssl_); mbedtls_ssl_config_free(&tls_); mbedtls_x509_crt_free(&ca_); initialized_ = false; }
    }
    int read(char* data, std::size_t size) {
        std::uint64_t low, high;
        if (!initialized_ || stopping.load() || !koko_radio_has_ip() || !config_.clock.bounds(milliseconds(), low, high)) return -1;
        const int rc = mbedtls_ssl_read(&ssl_, reinterpret_cast<unsigned char*>(data), size);
        return again(rc) ? 0 : rc > 0 ? rc : -1;
    }
    int write(const char* data, std::size_t size) {
        if (!initialized_) return -1;
        const int rc = mbedtls_ssl_write(&ssl_, reinterpret_cast<const unsigned char*>(data), size);
        return again(rc) ? 0 : rc > 0 ? rc : -1;
    }
    bool random(std::array<std::uint8_t, 4>& mask) { return psa_generate_random(mask.data(), mask.size()) == PSA_SUCCESS; }
    std::uint64_t now() { return milliseconds(); }
    void yield() { vTaskDelay(1); }

private:
    std::string_view token() const { return {config_.token.data(), config_.token.size()}; }
    static bool late(std::uint64_t end) { return stopping.load() || milliseconds() >= end; }
    bool fail(WssStage stage, int code = 0, std::uint32_t flags = 0) {
        mediaDiagnostics.wssFailures.fetch_add(1);
        mediaDiagnostics.report(stage, code, flags);
        close();
        return false;
    }
    bool refuse(WssStage stage, int code = 0) {
        mediaDiagnostics.wssFailures.fetch_add(1);
        mediaDiagnostics.report(stage, code);
        return false;
    }
    bool dial(std::uint64_t end) {
        fd_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (fd_ < 0) return fail(WssStage::socket, errno);
        if (fcntl(fd_, F_SETFL, O_NONBLOCK) < 0) return fail(WssStage::nonblock, errno);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<std::uint16_t>(config_.port));
        std::memcpy(&address.sin_addr.s_addr, config_.ip.data(), 4);
        if (connect(fd_, reinterpret_cast<sockaddr*>(&address), sizeof address) == 0) return true;
        if (errno != EINPROGRESS && errno != EWOULDBLOCK) return fail(WssStage::connect, errno);
        for (;;) {
            if (late(end)) return fail(WssStage::connectTimeout);
            fd_set set; FD_ZERO(&set); FD_SET(fd_, &set);
            timeval wait{0, 20000};
            const int rc = select(fd_ + 1, nullptr, &set, nullptr, &wait);
            if (rc < 0 && errno != EINTR) return fail(WssStage::select, errno);
            if (rc <= 0) continue;
            int error = 0; socklen_t size = sizeof error;
            if (getsockopt(fd_, SOL_SOCKET, SO_ERROR, &error, &size) < 0) return fail(WssStage::socketError, errno);
            return !error || fail(WssStage::socketError, error);
        }
    }
    bool sendAll(const char* data, std::size_t size, std::uint64_t end) {
        while (size) {
            if (late(end)) return false;
            const int wrote = write(data, size);
            if (wrote < 0) return false;
            if (!wrote) { yield(); continue; }
            data += wrote; size -= static_cast<std::size_t>(wrote);
        }
        return true;
    }
    bool upgrade(std::uint64_t end) {
        std::array<unsigned char, 16> nonce{};
        std::array<unsigned char, 25> key{};
        std::array<unsigned char, 20> digest{};
        std::array<unsigned char, 29> accept{};
        std::array<unsigned char, 60> input{};
        std::size_t size = 0;
        int rc = psa_generate_random(nonce.data(), nonce.size());
        if (rc != PSA_SUCCESS) return refuse(WssStage::upgradeRandom, rc);
        rc = mbedtls_base64_encode(key.data(), key.size(), &size, nonce.data(), nonce.size());
        if (rc || size != 24) return refuse(WssStage::upgradeKey, rc);
        std::memcpy(input.data(), key.data(), 24);
        std::memcpy(input.data() + 24, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", 36);
        rc = psa_hash_compute(PSA_ALG_SHA_1, input.data(), input.size(), digest.data(), digest.size(), &size);
        if (rc != PSA_SUCCESS || size != 20) return refuse(WssStage::upgradeHash, rc);
        rc = mbedtls_base64_encode(accept.data(), accept.size(), &size, digest.data(), digest.size());
        if (rc || size != 28) return refuse(WssStage::upgradeAccept, rc);
        std::array<char, 512> request{};
        const bool formed = device::ws::mediaUpgradeRequest(request, config_.port, token(), {reinterpret_cast<char*>(key.data()), 24}, size);
        const bool sent = formed && sendAll(request.data(), size, end);
        radio::wipeBytes(request.data(), request.size());
        if (!sent) return refuse(formed ? WssStage::upgradeWrite : WssStage::upgradeRequest);
        // One byte at a time up to the blank line: later bytes stay in TLS.
        size = 0;
        while (size < headers_.size() && !late(end)) {
            const int got = read(headers_.data() + size, 1);
            if (got < 0) return refuse(WssStage::upgradeRead);
            if (!got) { yield(); continue; }
            const std::string_view text(headers_.data(), ++size);
            if (size < 4 || text.substr(size - 4) != "\r\n\r\n") continue;
            return device::ws::verifyUpgrade(text, {reinterpret_cast<char*>(accept.data()), 28}) || refuse(WssStage::upgradeResponse);
        }
        return refuse(WssStage::upgradeTimeout);
    }

    radio::Provision config_;
    int fd_ = -1;
    bool initialized_ = false;
    mbedtls_ssl_context ssl_{};
    mbedtls_ssl_config tls_{};
    mbedtls_x509_crt ca_{};
    std::array<char, 4096> headers_{};
};

struct Media {
    Media(const radio::Provision& provision, MediaLink& link) : tls(provision), socket(tls), session(socket, link) {}
    MediaTls tls;
    MediaSocket<MediaTls> socket;
    MediaSession<MediaSocket<MediaTls>> session;
};
StaticTask_t control;
StackType_t stack[12288];
TaskHandle_t handle = nullptr;
std::atomic<unsigned> stackFree{0};

void run(void* argument) {
    auto& media = *static_cast<Media*>(argument);
    while (!stopping.load()) {
        if (!media.session.step(milliseconds)) vTaskDelay(pdMS_TO_TICKS(media.session.active() ? 2 : 20));
        else vTaskDelay(1);
        stackFree.store(static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr) * sizeof *stack), std::memory_order_relaxed);
    }
    // The link was revoked first. Finish it, so the control thread sees it closed.
    for (unsigned i = 0; i < 8 && media.session.step(milliseconds); ++i) {}
    media.socket.close();
    media.tls.wipe();
    quiesced.store(true, std::memory_order_release);
    vTaskDelete(nullptr);
}
}

bool startMediaTask(const radio::Provision& provision, MediaLink& link) {
    if (handle) return false;
    // Buffers and TLS contexts live in PSRAM. The TLS record buffers do not.
    void* memory = heap_caps_malloc(sizeof(Media), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!memory) return false;
    auto* media = new (memory) Media(provision, link);
    quiesced.store(false);
    handle = xTaskCreateStatic(run, "companion-media", sizeof stack / sizeof *stack, media, 1, stack, &control);
    if (handle) return true;
    media->tls.wipe();
    quiesced.store(true);
    return false;
}
void stopMediaTask() { stopping.store(true); }
bool mediaTaskQuiesced() { return quiesced.load(std::memory_order_acquire); }
unsigned mediaStackFree() { return stackFree.load(std::memory_order_relaxed); }
}

// The media task reads radio state, so it ends before the radio is torn down.
// This runs in the network worker: Stop and the control thread never wait here.
// Every blocking media step checks `stopping`, so the bound is a last resort.
extern "C" esp_err_t __real_koko_radio_stop();
extern "C" esp_err_t __wrap_koko_radio_stop() {
    koko::h3::stopMediaTask();
    for (unsigned i = 0; i < 500 && !koko::h3::mediaTaskQuiesced(); ++i) vTaskDelay(pdMS_TO_TICKS(10));
    return __real_koko_radio_stop();
}
