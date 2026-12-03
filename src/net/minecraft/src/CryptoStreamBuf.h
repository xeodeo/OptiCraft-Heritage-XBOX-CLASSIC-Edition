#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS

#include <cstddef>
#include <cstdint>
#include <streambuf>

class EncryptionAdapter340;

// From erluza 7b484725 (CryptoStreamBuf): zero-allocation AES-128-CFB8
// std::streambuf wrappers for PS2 1.12.2 online-mode connections.
// Uses fixed 4 KiB internal buffers and bulk sgetn/sputn (no per-byte
// heap allocations or virtual calls).
class CryptoIStreamBuf final : public std::streambuf
{
public:
	CryptoIStreamBuf(std::streambuf *underlying, EncryptionAdapter340 *crypto);
	~CryptoIStreamBuf() override = default;

protected:
	int_type underflow() override;

private:
	static constexpr std::size_t kBufferSize = 4096;
	std::streambuf *underlying_;
	EncryptionAdapter340 *crypto_;
	uint8_t cipher_[kBufferSize];
	char plain_[kBufferSize];
	std::size_t decryptedBytes_ = 0;
	std::uint64_t decryptedNs_ = 0;
};

class CryptoOStreamBuf final : public std::streambuf
{
public:
	CryptoOStreamBuf(std::streambuf *underlying, EncryptionAdapter340 *crypto);
	~CryptoOStreamBuf() override;

protected:
	int_type overflow(int_type c) override;
	int_type sync() override;
	std::streamsize xsputn(const char_type *s, std::streamsize n) override;

private:
	bool flushBuffer();

	static constexpr std::size_t kBufferSize = 4096;
	std::streambuf *underlying_;
	EncryptionAdapter340 *crypto_;
	char plain_[kBufferSize];
	char cipher_[kBufferSize];
};

#endif // PLATFORM_PS2 && PLATFORM_CONSOLE_TLS
