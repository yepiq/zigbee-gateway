#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <esp_idf_version.h>
#if ESP_IDF_VERSION_MAJOR >= 6
#include <psa/crypto.h>
#else
#include <mbedtls/sha256.h>
#endif

namespace esphome::zigbee_gateway {

// ESP-IDF 6 switched to Mbed TLS 4 and initializes PSA at startup. Keep
// failures visible to the updater at every step of both streaming hashes.
class FirmwareSha256 {
 public:
  FirmwareSha256() = default;
  FirmwareSha256(const FirmwareSha256 &) = delete;
  FirmwareSha256 &operator=(const FirmwareSha256 &) = delete;
  ~FirmwareSha256() { this->reset(); }

  bool start() {
    this->reset();
    this->active_ = true;
#if ESP_IDF_VERSION_MAJOR >= 6
    const bool ok = psa_hash_setup(&this->ctx_, PSA_ALG_SHA_256) == PSA_SUCCESS;
#else
    mbedtls_sha256_init(&this->ctx_);
    const bool ok = mbedtls_sha256_starts(&this->ctx_, 0) == 0;
#endif
    if (!ok)
      this->reset();
    return ok;
  }

  bool update(const uint8_t *data, size_t length) {
    if (!this->active_)
      return false;
#if ESP_IDF_VERSION_MAJOR >= 6
    const bool ok = psa_hash_update(&this->ctx_, data, length) == PSA_SUCCESS;
#else
    const bool ok = mbedtls_sha256_update(&this->ctx_, data, length) == 0;
#endif
    if (!ok)
      this->reset();
    return ok;
  }

  bool finish(std::array<uint8_t, 32> &digest) {
    if (!this->active_)
      return false;
#if ESP_IDF_VERSION_MAJOR >= 6
    size_t written = 0;
    const bool ok = psa_hash_finish(&this->ctx_, digest.data(), digest.size(), &written) == PSA_SUCCESS &&
                    written == digest.size();
#else
    const bool ok = mbedtls_sha256_finish(&this->ctx_, digest.data()) == 0;
#endif
    this->reset();
    return ok;
  }

  void reset() {
    if (!this->active_)
      return;
#if ESP_IDF_VERSION_MAJOR >= 6
    psa_hash_abort(&this->ctx_);
#else
    mbedtls_sha256_free(&this->ctx_);
#endif
    this->active_ = false;
  }

 private:
#if ESP_IDF_VERSION_MAJOR >= 6
  psa_hash_operation_t ctx_ = PSA_HASH_OPERATION_INIT;
#else
  mbedtls_sha256_context ctx_{};
#endif
  bool active_{false};
};

}  // namespace esphome::zigbee_gateway
