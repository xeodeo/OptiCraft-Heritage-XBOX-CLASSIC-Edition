#pragma once

#include "platform/PlatformConfig.h"

#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// From erluza 7b484725 (EncryptionAdapter_189): clean-room Minecraft 1.12.2
// protocol encryption adapter (RSA-PKCS1v15 handshake + Minecraft signed SHA-1
// server hash + zero-allocation AES-128-CFB8 stream cipher).
struct EncryptionAdapter340Impl;

class EncryptionAdapter340
{
public:
	EncryptionAdapter340();
	~EncryptionAdapter340();

	EncryptionAdapter340(const EncryptionAdapter340 &) = delete;
	EncryptionAdapter340 &operator=(const EncryptionAdapter340 &) = delete;

	// Parses 1.12.2 Login Encryption Request (0x01):
	//   serverId(String), publicKeyLen(VarInt), publicKey(DER SPKI),
	//   verifyTokenLen(VarInt), verifyToken(byte[])
	// Generates a 16-byte shared secret, RSA-encrypts secret & verify token,
	// computes Minecraft's signed SHA-1 server hash, installs AES-128-CFB8 keys,
	// and immediately frees RSA/DRBG/entropy state (~600 bytes resident).
	bool setupEncryption(const uint8_t *payload, std::size_t len);

	// Serverbound Login Encryption Response (0x01) payload.
	const std::vector<uint8_t> &encryptionResponse() const { return encryptionResponse_; }

	// Minecraft signed two's-complement SHA-1 hex digest for sessionserver join.
	const std::string &sessionHash() const { return sessionHash_; }

	bool isEncrypted() const { return encrypted_; }

	// Zero-allocation AES-128-CFB8 stream transforms (separate enc/dec state:
	// encryptBytes runs on writeThread, decryptBytes runs on readThread).
	bool encryptBytes(const uint8_t *input, uint8_t *output, std::size_t len);
	bool decryptBytes(const uint8_t *input, uint8_t *output, std::size_t len);

private:
	EncryptionAdapter340Impl *impl_ = nullptr;
	std::vector<uint8_t> encryptionResponse_;
	std::string sessionHash_;
	bool encrypted_ = false;
};

#endif // PLATFORM_PS2 && PLATFORM_CONSOLE_TLS
