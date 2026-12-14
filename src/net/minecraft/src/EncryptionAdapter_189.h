#pragma once

// EncryptionAdapter_189 -- Minecraft 1.8.9 login encryption adapter.
//
// Clean-room implementation of the protocol behavior documented on wiki.vg
// and the Minecraft Wiki ("Protocol Encryption" page):
//
//   * Client generates a random 16-byte shared secret.
//   * Encrypts sharedSecret + verifyToken with the server's RSA public key
//     (PKCS#1 v1.5, DER X.509 SubjectPublicKeyInfo).
//   * Sends Encryption Response (two 128-byte encrypted arrays).
//   * Enables AES-128-CFB8 (feedback 8 bits, key = IV = shared secret) on
//     the socket; every subsequent byte (frame length, packet id, payload)
//     is encrypted as a continuous stream.
//   * Computes SHA1(serverId + sharedSecret + publicKeyDer) as the session
//     hash sent to the Mojang session server.
//
// Uses mbedtls (already a project dependency, pinned submodule) for RSA,
// AES, SHA1 and CTR_DRBG. No ViaVersion code is copied -- only the
// observable wire behavior is reproduced.
//
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Opaque forward declaration so the header does not expose mbedtls types.
struct EncryptionAdapter_189Impl;

class EncryptionAdapter_189
{
public:
	EncryptionAdapter_189();
	~EncryptionAdapter_189();

	EncryptionAdapter_189(const EncryptionAdapter_189 &) = delete;
	EncryptionAdapter_189 &operator=(const EncryptionAdapter_189 &) = delete;

	// Parse an Encryption Request payload (serverId string, publicKey DER,
	// verifyToken), generate the shared secret, RSA-encrypt it, and prepare
	// the Encryption Response. Returns false on malformed input.
	bool setupEncryption(const uint8_t *payload, std::size_t len);
	bool setupEncryption(const uint8_t *payload, std::size_t len, bool shortLengths);
	bool setupEncryptionRaw(const uint8_t *serverId, std::size_t serverIdLen,
	                        const uint8_t *publicKeyDer, std::size_t publicKeyLen,
	                        const uint8_t *verifyToken, std::size_t verifyTokenLen,
	                        bool shortLengths);

	// Returns the Encryption Response packet payload (serverbound, id 0x01):
	//   VarInt len(128) + encryptedSharedSecret(128) +
	//   VarInt len(128) + encryptedVerifyToken(128)
	const std::vector<uint8_t> &encryptionResponse() const;

	// AES-128-CFB8 encrypt/decrypt (key = IV = shared secret).
	// Output is appended to `out`; returns false on error.
	bool encrypt(const uint8_t *input, std::size_t inputLen, std::vector<uint8_t> &out) const;
	bool decrypt(const uint8_t *input, std::size_t inputLen, std::vector<uint8_t> &out) const;

	// SHA1(sessionId string + sharedSecret + publicKeyDer) hex digest,
	// sent to the Mojang session server during online-mode login.
	const std::string &sessionHash() const;

	bool isEncrypted() const { return encrypted_; }

private:
	bool rsaEncryptPkcs1v15(const uint8_t *input, std::size_t inputLen, std::vector<uint8_t> &out) const;
	bool computeSessionHash(const uint8_t *serverId, std::size_t serverIdLen,
	                        const uint8_t *publicKeyDer, std::size_t publicKeyLen);

	EncryptionAdapter_189Impl *impl_;

	std::vector<uint8_t> sharedSecret_; // 16 bytes
	std::vector<uint8_t> encryptionResponse_;
	std::string sessionHash_;
	bool encrypted_ = false;
};
