// EncryptionAdapter_189.cpp -- see the header for the design contract.
//
// Wire behavior reproduced from the publicly documented protocol:
//   https://wiki.vg/Protocol_Encryption
//   https://minecraft.wiki/w/Java_Edition_protocol/Encryption
//
// Clean-room: no ViaVersion / ViaLegacy / ViaRewind / ViaBackwards code is
// copied; only the observable wire format and cryptographic steps are
// implemented independently using mbedtls (project dependency).
//
// Encryption Request (clientbound, login, id 0x01):
//   serverId:       String (VarInt length + UTF-8 bytes)
//   publicKeyLen:   VarInt
//   publicKey:      byte[]  (DER X.509 SubjectPublicKeyInfo, RSA)
//   verifyTokenLen: VarInt
//   verifyToken:    byte[]
//
// Encryption Response (serverbound, login, id 0x01):
//   encryptedSharedSecretLen: VarInt (= 128)
//   encryptedSharedSecret:    byte[128]
//   encryptedVerifyTokenLen:  VarInt (= 128)
//   encryptedVerifyToken:     byte[128]
//
// After sending the response, both sides enable AES-128-CFB8 with
// key = IV = sharedSecret, feedback size 8 bits. The cipher is a
// continuous stream: not restarted per packet.

#include "EncryptionAdapter_189.h"

#include <mbedtls/aes.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/error.h>
#include <mbedtls/pk.h>
#include <mbedtls/rsa.h>
#include <mbedtls/sha1.h>

#include <cstring>
#include <sstream>
#include <vector>

struct EncryptionAdapter_189Impl
{
	mbedtls_pk_context pk;   // server's RSA public key (parsed from DER)
	mbedtls_aes_context aesEnc; // AES-128-CFB8 encrypt (key = shared secret)
	mbedtls_aes_context aesDec; // AES-128-CFB8 decrypt (key = shared secret)
	uint8_t aesIvEnc[16];       // running IV for encryption
	uint8_t aesIvDec[16];       // running IV for decryption
	bool aesReady = false;      // true once shared secret is installed

	mbedtls_ctr_drbg_context ctrDrbg;
	mbedtls_entropy_context entropy;
	bool rngReady = false;

	EncryptionAdapter_189Impl()
	{
		mbedtls_pk_init(&pk);
		mbedtls_aes_init(&aesEnc);
		mbedtls_aes_init(&aesDec);
		mbedtls_ctr_drbg_init(&ctrDrbg);
		mbedtls_entropy_init(&entropy);
	}
	~EncryptionAdapter_189Impl()
	{
		mbedtls_pk_free(&pk);
		mbedtls_aes_free(&aesEnc);
		mbedtls_aes_free(&aesDec);
		mbedtls_ctr_drbg_free(&ctrDrbg);
		mbedtls_entropy_free(&entropy);
	}
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

namespace
{

// Write a VarInt to a byte vector.
void writeVarint(std::vector<uint8_t> &out, uint32_t value)
{
	while (true)
	{
		uint8_t chunk = static_cast<uint8_t>(value & 0x7F);
		value >>= 7;
		if (value)
			out.push_back(static_cast<uint8_t>(chunk | 0x80));
		else
		{
			out.push_back(chunk);
			return;
		}
	}
}

// Hex-encode a byte buffer (lowercase).
std::string hexEncode(const uint8_t *data, std::size_t len)
{
	static const char hex[] = "0123456789abcdef";
	std::string out;
	out.reserve(len * 2);
	for (std::size_t i = 0; i < len; ++i)
	{
		out.push_back(hex[(data[i] >> 4) & 0xF]);
		out.push_back(hex[data[i] & 0xF]);
	}
	return out;
}

} // namespace

// ---------------------------------------------------------------------------
// EncryptionAdapter_189
// ---------------------------------------------------------------------------

EncryptionAdapter_189::EncryptionAdapter_189()
	: impl_(new EncryptionAdapter_189Impl())
{
}

EncryptionAdapter_189::~EncryptionAdapter_189()
{
	delete impl_;
}

bool EncryptionAdapter_189::setupEncryption(const uint8_t *payload, std::size_t len)
{
	return setupEncryption(payload, len, false);
}

bool EncryptionAdapter_189::setupEncryption(const uint8_t *payload, std::size_t len,
                                            bool shortLengths)
{
	std::size_t off = 0;

	if (off >= len)
		return false;
	uint32_t serverIdLen = 0;
	uint32_t shift = 0;
	for (int i = 0; i < 5; ++i)
	{
		if (off >= len)
			return false;
		uint8_t b = payload[off++];
		serverIdLen |= static_cast<uint32_t>(b & 0x7F) << shift;
		if (!(b & 0x80))
			break;
		shift += 7;
	}
	if (off + serverIdLen > len)
		return false;
	const uint8_t *serverId = payload + off;
	off += serverIdLen;

	auto readLen = [&](uint32_t &outLen) -> bool {
		if (shortLengths)
		{
			if (off + 2 > len)
				return false;
			outLen = static_cast<uint32_t>((static_cast<uint16_t>(payload[off]) << 8) |
			                               payload[off + 1]);
			off += 2;
			return true;
		}
		outLen = 0;
		uint32_t sh = 0;
		for (int i = 0; i < 5; ++i)
		{
			if (off >= len)
				return false;
			uint8_t b = payload[off++];
			outLen |= static_cast<uint32_t>(b & 0x7F) << sh;
			if (!(b & 0x80))
				return true;
			sh += 7;
		}
		return false;
	};

	uint32_t publicKeyLen = 0;
	if (!readLen(publicKeyLen) || off + publicKeyLen > len)
		return false;
	const uint8_t *publicKeyDer = payload + off;
	off += publicKeyLen;

	uint32_t verifyTokenLen = 0;
	if (!readLen(verifyTokenLen) || off + verifyTokenLen > len)
		return false;
	const uint8_t *verifyToken = payload + off;
	off += verifyTokenLen;

	return setupEncryptionRaw(serverId, serverIdLen, publicKeyDer, publicKeyLen,
	                          verifyToken, verifyTokenLen, shortLengths);
}

bool EncryptionAdapter_189::setupEncryptionRaw(const uint8_t *serverId, std::size_t serverIdLen,
                                               const uint8_t *publicKeyDer, std::size_t publicKeyLen,
                                               const uint8_t *verifyToken, std::size_t verifyTokenLen,
                                               bool shortLengths)
{

	// Parse the server's RSA public key from DER SubjectPublicKeyInfo
	// (the context itself is initialized once, by the Impl constructor).
	int rc = mbedtls_pk_parse_public_key(&impl_->pk, publicKeyDer, publicKeyLen);
	if (rc != 0)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	// Ensure it is actually RSA, and use PKCS#1 v1.5 padding (Minecraft
	// requires this exact padding for the login key exchange).
	if (mbedtls_pk_get_type(&impl_->pk) != MBEDTLS_PK_RSA)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	mbedtls_rsa_context *rsa = mbedtls_pk_rsa(impl_->pk);
	if (rsa == nullptr)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	mbedtls_rsa_set_padding(rsa, MBEDTLS_RSA_PKCS_V15, MBEDTLS_MD_NONE);
	// Encrypted blocks are one modulus length each; the wire lengths in
	// the Encryption Response follow whatever the server's key size is.
	const std::size_t modLen = mbedtls_pk_get_len(&impl_->pk);

	// Seed the RNG (CTR_DRBG + entropy) if not already done; the contexts
	// themselves are initialized once, by the Impl constructor.
	if (!impl_->rngReady)
	{
		// No custom entropy source: mbedtls defaults use platform entropy
		// hooks (configured per-platform elsewhere in the project).
		rc = mbedtls_ctr_drbg_seed(&impl_->ctrDrbg, mbedtls_entropy_func,
		                           &impl_->entropy, nullptr, 0);
		if (rc != 0)
		{
			mbedtls_pk_free(&impl_->pk);
			return false;
		}
		impl_->rngReady = true;
	}

	// Generate the 16-byte shared secret.
	sharedSecret_.assign(16, 0);
	rc = mbedtls_ctr_drbg_random(&impl_->ctrDrbg, sharedSecret_.data(), 16);
	if (rc != 0)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}

	// RSA-encrypt the shared secret (PKCS#1 v1.5).
	std::vector<uint8_t> encryptedSharedSecret;
	if (!rsaEncryptPkcs1v15(sharedSecret_.data(), sharedSecret_.size(),
	                        encryptedSharedSecret))
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	if (encryptedSharedSecret.size() != modLen)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}

	// RSA-encrypt the verify token (PKCS#1 v1.5).
	std::vector<uint8_t> encryptedVerifyToken;
	if (!rsaEncryptPkcs1v15(verifyToken, verifyTokenLen, encryptedVerifyToken))
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	if (encryptedVerifyToken.size() != modLen)
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}

	// Compute the session hash: SHA1(serverId + sharedSecret + publicKeyDer).
	if (!computeSessionHash(serverId, serverIdLen, publicKeyDer, publicKeyLen))
	{
		mbedtls_pk_free(&impl_->pk);
		return false;
	}

	std::vector<uint8_t> resp;
	auto emitField = [&](const std::vector<uint8_t> &blob) {
		if (shortLengths)
		{
			resp.push_back(static_cast<uint8_t>((blob.size() >> 8) & 0xFF));
			resp.push_back(static_cast<uint8_t>(blob.size() & 0xFF));
		}
		else
		{
			writeVarint(resp, static_cast<uint32_t>(blob.size()));
		}
		resp.insert(resp.end(), blob.begin(), blob.end());
	};
	emitField(encryptedSharedSecret);
	emitField(encryptedVerifyToken);
	encryptionResponse_ = std::move(resp);

	// Install AES-128-CFB8 with key = IV = shared secret (the contexts
	// themselves are initialized once, by the Impl constructor). CFB8
	// derives its keystream from the *encryption* direction of the block
	// cipher both ways (mbedtls_aes_crypt_cfb8 runs ECB-ENCRYPT internally
	// for MBEDTLS_AES_DECRYPT as well), so both contexts take the forward
	// key schedule; setkey_dec would reverse it and garble the stream.
	if (mbedtls_aes_setkey_enc(&impl_->aesEnc, sharedSecret_.data(), 128) != 0 ||
	    mbedtls_aes_setkey_enc(&impl_->aesDec, sharedSecret_.data(), 128) != 0)
	{
		mbedtls_aes_free(&impl_->aesEnc);
		mbedtls_aes_free(&impl_->aesDec);
		mbedtls_pk_free(&impl_->pk);
		return false;
	}
	std::memcpy(impl_->aesIvEnc, sharedSecret_.data(), 16);
	std::memcpy(impl_->aesIvDec, sharedSecret_.data(), 16);
	impl_->aesReady = true;
	encrypted_ = true;
	return true;
}

bool EncryptionAdapter_189::rsaEncryptPkcs1v15(const uint8_t *input,
                                               std::size_t inputLen,
                                               std::vector<uint8_t> &out) const
{
	// RSAES-PKCS1-v1_5: mbedtls_pk_encrypt pads the short input into a
	// modulus-length block using the padding mode configured during setup
	// (MBEDTLS_RSA_PKCS_V15). The low-level mbedtls_rsa_public would
	// instead do raw RSA and read modulus-length bytes off the input.
	const std::size_t modLen = mbedtls_pk_get_len(&impl_->pk);
	if (modLen == 0)
		return false;
	out.assign(modLen, 0);
	std::size_t olen = 0;
	int rc = mbedtls_pk_encrypt(&impl_->pk, input, inputLen, out.data(), &olen,
	                            out.size(), mbedtls_ctr_drbg_random,
	                            &impl_->ctrDrbg);
	if (rc != 0 || olen != modLen)
	{
		out.clear();
		return false;
	}
	return true;
}

bool EncryptionAdapter_189::computeSessionHash(const uint8_t *serverId,
                                               std::size_t serverIdLen,
                                               const uint8_t *publicKeyDer,
                                               std::size_t publicKeyLen)
{
	uint8_t hash[20];
	mbedtls_sha1_context sha;
	mbedtls_sha1_init(&sha);
	mbedtls_sha1_starts(&sha);
	mbedtls_sha1_update(&sha, serverId, serverIdLen);
	mbedtls_sha1_update(&sha, sharedSecret_.data(), sharedSecret_.size());
	mbedtls_sha1_update(&sha, publicKeyDer, publicKeyLen);
	mbedtls_sha1_finish(&sha, hash);
	mbedtls_sha1_free(&sha);

	// Format as Java's `new BigInteger(digest).toString(16)`: signed 160-bit
	// two's complement without leading zeroes (with '-' prefix if negative).
	const bool negative = (hash[0] & 0x80u) != 0;
	if (negative)
	{
		uint16_t carry = 1;
		for (int i = 19; i >= 0; --i)
		{
			const uint16_t v = static_cast<uint16_t>(static_cast<uint8_t>(~hash[i])) + carry;
			hash[i] = static_cast<uint8_t>(v & 0xFFu);
			carry = v >> 8;
		}
	}
	const std::string raw = hexEncode(hash, sizeof(hash));
	const std::size_t firstNonZero = raw.find_first_not_of('0');
	if (firstNonZero == std::string::npos)
	{
		sessionHash_ = "0";
	}
	else
	{
		const std::string trimmed = raw.substr(firstNonZero);
		sessionHash_ = negative ? ("-" + trimmed) : trimmed;
	}
	return true;
}

const std::vector<uint8_t> &EncryptionAdapter_189::encryptionResponse() const
{
	return encryptionResponse_;
}

const std::string &EncryptionAdapter_189::sessionHash() const
{
	return sessionHash_;
}

bool EncryptionAdapter_189::encrypt(const uint8_t *input, std::size_t inputLen,
                                    std::vector<uint8_t> &out) const
{
	if (!impl_->aesReady || inputLen == 0)
	{
		if (inputLen)
			out.insert(out.end(), input, input + inputLen);
		return true;
	}
	std::size_t start = out.size();
	out.resize(out.size() + inputLen);
	int rc = mbedtls_aes_crypt_cfb8(&impl_->aesEnc, MBEDTLS_AES_ENCRYPT,
	                                inputLen, impl_->aesIvEnc,
	                                input, &out[start]);
	return rc == 0;
}

bool EncryptionAdapter_189::decrypt(const uint8_t *input, std::size_t inputLen,
                                    std::vector<uint8_t> &out) const
{
	if (!impl_->aesReady || inputLen == 0)
	{
		if (inputLen)
			out.insert(out.end(), input, input + inputLen);
		return true;
	}
	std::size_t start = out.size();
	out.resize(out.size() + inputLen);
	int rc = mbedtls_aes_crypt_cfb8(&impl_->aesDec, MBEDTLS_AES_DECRYPT,
	                                inputLen, impl_->aesIvDec,
	                                input, &out[start]);
	return rc == 0;
}
