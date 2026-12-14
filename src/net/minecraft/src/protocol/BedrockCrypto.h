#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace protocol
{

struct BedrockCryptoImpl;

// Clean-room Bedrock Edition cryptographic helper:
//  - Generates ephemeral SECP384R1 keypair + DER SPKI base64 identityPublicKey
//  - Signs ES384 (SHA-384 ECDSA) self-signed offline identity & clientData JWTs
//  - Parses ServerToClientHandshake JWT ("x5u" + "salt"), derives SHA-256(salt||Z)
//  - Runs streaming AES-256-CTR + 8-byte SHA-256 per-packet integrity trailer
class BedrockCrypto
{
public:
	static std::string base64UrlEncode(const uint8_t *data, std::size_t len);
	static std::string base64Encode(const uint8_t *data, std::size_t len);
	static bool base64Decode(const std::string &in, std::vector<uint8_t> &out);

	BedrockCrypto();
	~BedrockCrypto();

	BedrockCrypto(const BedrockCrypto &) = delete;
	BedrockCrypto &operator=(const BedrockCrypto &) = delete;

	bool initKeyPair();
	const std::string &publicKeySpkiBase64() const { return spkiBase64_; }

	bool signJwtEs384(const std::string &headerJson, const std::string &payloadJson,
	                  std::string &jwtOut);

	// Derive AES-256-CTR shared cipher from ServerToClientHandshake JWT string.
	bool initSessionFromHandshakeJwt(const std::string &jwt);
	// Direct helper (used in unit tests) for peer SPKI DER + salt bytes.
	bool deriveSharedSecretFromSpki(const uint8_t *peerSpkiDer, std::size_t peerLen,
	                                const uint8_t *salt, std::size_t saltLen);

	bool isEncryptionEnabled() const { return encReady_; }

	bool encryptPacket(const uint8_t *plain, std::size_t len, std::vector<uint8_t> &out);
	bool decryptPacket(const uint8_t *cipher, std::size_t len, std::vector<uint8_t> &out);

private:
	std::unique_ptr<BedrockCryptoImpl> impl_;
	std::string spkiBase64_;
	bool encReady_ = false;
};

} // namespace protocol
