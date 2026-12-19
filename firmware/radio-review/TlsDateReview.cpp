#include "device/CertificateTime.hpp"
#include <esp_timer.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>

namespace {
int dates(void* context, mbedtls_x509_crt* cert, int, std::uint32_t* flags) {
    if (!context || !cert || !flags) return MBEDTLS_ERR_X509_FATAL_ERROR;
    const auto calendar=[](const mbedtls_x509_time& t) {
        return koko::device::Calendar{t.year,t.mon,t.day,t.hour,t.min,t.sec};
    };
    const auto now=esp_timer_get_time();
    if (now<0) return MBEDTLS_ERR_X509_FATAL_ERROR;
    using koko::device::CertTime;
    switch (koko::device::certTime(*static_cast<const koko::device::CertificateClock*>(context),
                                  static_cast<std::uint64_t>(now)/1000,
                                  calendar(cert->valid_from),calendar(cert->valid_to))) {
    case CertTime::valid: break;
    case CertTime::future: *flags |= MBEDTLS_X509_BADCERT_FUTURE; break;
    case CertTime::expired: *flags |= MBEDTLS_X509_BADCERT_EXPIRED; break;
    case CertTime::unknown: *flags |= MBEDTLS_X509_BADCERT_OTHER; break;
    }
    // Never clear chain, signature, name, key usage or existing time failures.
    return 0;
}
}

// Link review only. The caller must separately configure trusted CA,
// expected hostname, RNG, socket and handshake; never use a null clock.
extern "C" bool koko_tls_date_review(mbedtls_ssl_config* config,
                                     koko::device::CertificateClock* clock) {
    if (!config || !clock) return false;
    std::uint64_t lower,upper;
    const auto now=esp_timer_get_time();
    if (now<0 || !clock->bounds(static_cast<std::uint64_t>(now)/1000,lower,upper)) return false;
    mbedtls_ssl_conf_authmode(config,MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_verify(config,dates,clock);
    return true;
}
