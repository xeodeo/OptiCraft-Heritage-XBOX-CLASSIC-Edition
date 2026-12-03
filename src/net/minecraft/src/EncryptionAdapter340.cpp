// From erluza 7b484725 (EncryptionAdapter_189): clean-room Minecraft 1.12.2
// RSA PKCS#1 v1.5 + signed SHA-1 server hash + zero-allocation AES-128-CFB8.
#include "EncryptionAdapter340.h"

#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS

#include "platform/Log.h"

#include <mbedtls/aes.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/rsa.h>
#include <mbedtls/sha1.h>

#include <cstring>

struct EncryptionAdapter340Impl
{
	mbedtls_aes_context aesEnc;
	mbedtls_aes_context aesDec;
	uint8_t aesIvEnc[16];
	uint8_t aesIvDec[16];
	bool aesReady = false;

	EncryptionAdapter340Impl()
	{
		mbedtls_aes_init(&aesEnc);
		mbedtls_aes_init(&aesDec);
		std::memset(aesIvEnc, 0, sizeof(aesIvEnc));
		std::memset(aesIvDec, 0, sizeof(aesIvDec));
	}

	~EncryptionAdapter340Impl()
	{
		mbedtls_aes_free(&aesEnc);
		mbedtls_aes_free(&aesDec);
		std::memset(aesIvEnc, 0, sizeof(aesIvEnc));
		std::memset(aesIvDec, 0, sizeof(aesIvDec));
	}
};

namespace
{
bool readVarint(const uint8_t *payload, std::size_t len, std::size_t &off, uint32_t &out)
{
	out = 0;
	uint32_t shift = 0;
	for (int i = 0; i < 5; ++i)
	{
		if (off >= len)
			return false;
		const uint8_t b = payload[off++];
		out |= static_cast<uint32_t>(b & 0x7Fu) << shift;
		if ((b & 0x80u) == 0)
			return true;
		shift += 7;
	}
	return false;
}

void writeVarint(std::vector<uint8_t> &out, uint32_t value)
{
	for (;;)
	{
		const uint8_t chunk = static_cast<uint8_t>(value & 0x7Fu);
		value >>= 7;
		if (value != 0)
			out.push_back(static_cast<uint8_t>(chunk | 0x80u));
		else
		{
			out.push_back(chunk);
			return;
		}
	}
}

// Minecraft's signed BigInteger(sha1).toString(16):
// If bit 159 is set, negate via two's complement and prefix '-', stripping leading zeros.
std::string minecraftSignedSha1Hex(uint8_t digest[20])
{
	const bool negative = (digest[0] & 0x80u) != 0;
	if (negative)
	{
		unsigned carry = 1;
		for (int i = 19; i >= 0; --i)
		{
			const unsigned v = static_cast<unsigned>(~digest[i] & 0xFFu) + carry;
			digest[i] = static_cast<uint8_t>(v & 0xFFu);
			carry = v >> 8;
		}
	}

	static const char hexDigits[] = "0123456789abcdef";
	std::string out;
	out.reserve(41);
	if (negative)
		out.push_back('-');
	bool started = false;
	for (int i = 0; i < 20; ++i)
	{
		const uint8_t hi = (digest[i] >> 4) & 0x0Fu;
		const uint8_t lo = digest[i] & 0x0Fu;
		if (started || hi != 0)
		{
			out.push_back(hexDigits[hi]);
			started = true;
		}
		if (started || lo != 0)
		{
			out.push_back(hexDigits[lo]);
			started = true;
		}
	}
	if (!started)
		out.push_back('0');
	return out;
}
} // namespace

EncryptionAdapter340::EncryptionAdapter340()
	: impl_(new EncryptionAdapter340Impl())
{
}

EncryptionAdapter340::~EncryptionAdapter340()
{
	delete impl_;
	impl_ = nullptr;
}

bool EncryptionAdapter340::setupEncryption(const uint8_t *payload, std::size_t len)
{
	if (payload == nullptr || len == 0 || impl_ == nullptr)
		return false;

	std::size_t off = 0;
	uint32_t serverIdLen = 0;
	if (!readVarint(payload, len, off, serverIdLen) || off + serverIdLen > len)
		return false;
	const uint8_t *serverId = payload + off;
	off += serverIdLen;

	uint32_t publicKeyLen = 0;
	if (!readVarint(payload, len, off, publicKeyLen) || publicKeyLen == 0 || off + publicKeyLen > len)
		return false;
	const uint8_t *publicKeyDer = payload + off;
	off += publicKeyLen;

	uint32_t verifyTokenLen = 0;
	if (!readVarint(payload, len, off, verifyTokenLen) || verifyTokenLen == 0 || off + verifyTokenLen > len)
		return false;
	const uint8_t *verifyToken = payload + off;
	off += verifyTokenLen;

	// Temporary RSA/DRBG/entropy contexts: freed immediately when setupEncryption returns.
	mbedtls_pk_context pk;
	mbedtls_entropy_context entropy;
	mbedtls_ctr_drbg_context drbg;
	mbedtls_pk_init(&pk);
	mbedtls_entropy_init(&entropy);
	mbedtls_ctr_drbg_init(&drbg);

	struct Cleanup
	{
		mbedtls_pk_context &pk;
		mbedtls_ctr_drbg_context &drbg;
		mbedtls_entropy_context &entropy;
		~Cleanup()
		{
			mbedtls_pk_free(&pk);
			mbedtls_ctr_drbg_free(&drbg);
			mbedtls_entropy_free(&entropy);
		}
	} cleanup{pk, drbg, entropy};

	static const unsigned char pers[] = "opticraft-ps2-340";
	if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy, pers, sizeof(pers) - 1) != 0)
	{
		MC_LOG_ERROR("net340", "encryption: ctr_drbg_seed failed\n");
		return false;
	}

	if (mbedtls_pk_parse_public_key(&pk, publicKeyDer, publicKeyLen) != 0 ||
	    !mbedtls_pk_can_do(&pk, MBEDTLS_PK_RSA))
	{
		MC_LOG_ERROR("net340", "encryption: failed to parse server RSA public key\n");
		return false;
	}

	const std::size_t modLen = mbedtls_pk_get_len(&pk);
	if (modLen == 0 || modLen > 512)
		return false;

	uint8_t sharedSecret[16];
	if (mbedtls_ctr_drbg_random(&drbg, sharedSecret, sizeof(sharedSecret)) != 0)
		return false;

	std::vector<uint8_t> encSecret(modLen, 0);
	std::size_t encSecretLen = 0;
	if (mbedtls_pk_encrypt(&pk, sharedSecret, sizeof(sharedSecret),
	                       encSecret.data(), &encSecretLen, encSecret.size(),
	                       mbedtls_ctr_drbg_random, &drbg) != 0 ||
	    encSecretLen != modLen)
	{
		MC_LOG_ERROR("net340", "encryption: RSA encrypt shared secret failed\n");
		return false;
	}

	std::vector<uint8_t> encVerify(modLen, 0);
	std::size_t encVerifyLen = 0;
	if (mbedtls_pk_encrypt(&pk, verifyToken, verifyTokenLen,
	                       encVerify.data(), &encVerifyLen, encVerify.size(),
	                       mbedtls_ctr_drbg_random, &drbg) != 0 ||
	    encVerifyLen != modLen)
	{
		MC_LOG_ERROR("net340", "encryption: RSA encrypt verify token failed\n");
		return false;
	}

	// Compute Minecraft signed SHA-1 server hash: SHA1(serverId + sharedSecret + publicKeyDer).
	uint8_t sha1[20];
	mbedtls_sha1_context sha;
	mbedtls_sha1_init(&sha);
	mbedtls_sha1_starts(&sha);
	if (serverIdLen > 0)
		mbedtls_sha1_update(&sha, serverId, serverIdLen);
	mbedtls_sha1_update(&sha, sharedSecret, sizeof(sharedSecret));
	mbedtls_sha1_update(&sha, publicKeyDer, publicKeyLen);
	mbedtls_sha1_finish(&sha, sha1);
	mbedtls_sha1_free(&sha);
	sessionHash_ = minecraftSignedSha1Hex(sha1);

	// Prepare Encryption Response (serverbound login packet 0x01 payload).
	encryptionResponse_.clear();
	encryptionResponse_.reserve(modLen * 2 + 8);
	writeVarint(encryptionResponse_, static_cast<uint32_t>(encSecret.size()));
	encryptionResponse_.insert(encryptionResponse_.end(), encSecret.begin(), encSecret.end());
	writeVarint(encryptionResponse_, static_cast<uint32_t>(encVerify.size()));
	encryptionResponse_.insert(encryptionResponse_.end(), encVerify.begin(), encVerify.end());

	// Install AES-128-CFB8 (key = IV = sharedSecret).
	// CFB8 runs forward AES-ECB encryption in both encrypt and decrypt directions.
	if (mbedtls_aes_setkey_enc(&impl_->aesEnc, sharedSecret, 128) != 0 ||
	    mbedtls_aes_setkey_enc(&impl_->aesDec, sharedSecret, 128) != 0)
	{
		std::memset(sharedSecret, 0, sizeof(sharedSecret));
		return false;
	}
	std::memcpy(impl_->aesIvEnc, sharedSecret, sizeof(sharedSecret));
	std::memcpy(impl_->aesIvDec, sharedSecret, sizeof(sharedSecret));
	std::memset(sharedSecret, 0, sizeof(sharedSecret));
	impl_->aesReady = true;
	encrypted_ = true;
	return true;
}

bool EncryptionAdapter340::encryptBytes(const uint8_t *input, uint8_t *output, std::size_t len)
{
	if (len == 0)
		return true;
	if (impl_ == nullptr || !impl_->aesReady)
	{
		if (output != input)
			std::memcpy(output, input, len);
		return true;
	}
	return mbedtls_aes_crypt_cfb8(&impl_->aesEnc, MBEDTLS_AES_ENCRYPT,
	                              len, impl_->aesIvEnc, input, output) == 0;
}

bool EncryptionAdapter340::decryptBytes(const uint8_t *input, uint8_t *output, std::size_t len)
{
	if (len == 0)
		return true;
	if (impl_ == nullptr || !impl_->aesReady)
	{
		if (output != input)
			std::memcpy(output, input, len);
		return true;
	}
	return mbedtls_aes_crypt_cfb8(&impl_->aesDec, MBEDTLS_AES_DECRYPT,
	                              len, impl_->aesIvDec, input, output) == 0;
}

#endif // PLATFORM_PS2 && PLATFORM_CONSOLE_TLS
