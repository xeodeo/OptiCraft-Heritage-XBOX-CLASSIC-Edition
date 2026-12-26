#include "protocol/BedrockCrypto.h"

#include <algorithm>
#include <cstring>
#include <vector>

#if !defined(NO_NETWORK) && !defined(PS2_REMOTE_DEBUG) && !defined(__PSP__)
#include <mbedtls/aes.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/ecdh.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/ecp.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <mbedtls/sha512.h>
#endif
#include "platform/NetCodeSection.h"
#if PLATFORM_XBOX
// Code from here on goes to the OCPROTO section, freed outside multiplayer
// (platform/NetCodeSection.h, buzon 244). After the includes on purpose: inline
// functions of shared headers must stay in .text.
#pragma code_seg("OCPROTO")
#endif

namespace protocol
{
namespace
{

const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const char kB64Url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

std::string encodeBase64Generic(const uint8_t *data, std::size_t len, const char *alpha, bool pad)
{
	std::string out;
	out.reserve(((len + 2u) / 3u) * 4u);
	std::size_t i = 0;
	while (i + 3u <= len)
	{
		const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
		                   (static_cast<uint32_t>(data[i + 1]) << 8) |
		                   static_cast<uint32_t>(data[i + 2]);
		out.push_back(alpha[(v >> 18) & 0x3Fu]);
		out.push_back(alpha[(v >> 12) & 0x3Fu]);
		out.push_back(alpha[(v >> 6) & 0x3Fu]);
		out.push_back(alpha[v & 0x3Fu]);
		i += 3u;
	}
	const std::size_t rem = len - i;
	if (rem == 1u)
	{
		const uint32_t v = static_cast<uint32_t>(data[i]) << 16;
		out.push_back(alpha[(v >> 18) & 0x3Fu]);
		out.push_back(alpha[(v >> 12) & 0x3Fu]);
		if (pad) { out.push_back('='); out.push_back('='); }
	}
	else if (rem == 2u)
	{
		const uint32_t v = (static_cast<uint32_t>(data[i]) << 16) |
		                   (static_cast<uint32_t>(data[i + 1]) << 8);
		out.push_back(alpha[(v >> 18) & 0x3Fu]);
		out.push_back(alpha[(v >> 12) & 0x3Fu]);
		out.push_back(alpha[(v >> 6) & 0x3Fu]);
		if (pad) out.push_back('=');
	}
	return out;
}

int b64Val(unsigned char c)
{
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	if (c == '+' || c == '-') return 62;
	if (c == '/' || c == '_') return 63;
	return -1;
}

std::string extractJsonStringField(const std::string &json, const char *field)
{
	const std::string needle = std::string("\"") + field + "\"";
	const std::size_t pos = json.find(needle);
	if (pos == std::string::npos) return {};
	const std::size_t colon = json.find(':', pos + needle.size());
	if (colon == std::string::npos) return {};
	const std::size_t q1 = json.find('"', colon + 1);
	if (q1 == std::string::npos) return {};
	const std::size_t q2 = json.find('"', q1 + 1);
	if (q2 == std::string::npos) return {};
	return json.substr(q1 + 1, q2 - q1 - 1);
}

constexpr uint8_t kSecp384r1SpkiPrefix[23] = {
    0x30, 0x76, 0x30, 0x10, 0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02,
    0x01, 0x06, 0x05, 0x2B, 0x81, 0x04, 0x00, 0x22, 0x03, 0x62, 0x00
};

} // namespace

std::string BedrockCrypto::base64UrlEncode(const uint8_t *data, std::size_t len)
{
	return encodeBase64Generic(data, len, kB64Url, false);
}

std::string BedrockCrypto::base64Encode(const uint8_t *data, std::size_t len)
{
	return encodeBase64Generic(data, len, kB64, true);
}

bool BedrockCrypto::base64Decode(const std::string &in, std::vector<uint8_t> &out)
{
	out.clear();
	uint32_t val = 0;
	int valb = -8;
	for (unsigned char ch : in)
	{
		if (ch == '=')
			break;
		const int d = b64Val(ch);
		if (d == -1)
		{
			if (ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t')
				continue;
			return false;
		}
		val = (val << 6) + static_cast<uint32_t>(d);
		valb += 6;
		if (valb >= 0)
		{
			out.push_back(static_cast<uint8_t>((val >> valb) & 0xFFu));
			valb -= 8;
		}
	}
	return true;
}

#if !defined(NO_NETWORK) && !defined(PS2_REMOTE_DEBUG) && !defined(__PSP__)

struct BedrockCryptoImpl
{
	mbedtls_ecp_group grp;
	mbedtls_mpi d;
	mbedtls_ecp_point Q;
	mbedtls_entropy_context entropy;
	mbedtls_ctr_drbg_context drbg;
	bool keyReady = false;

	uint8_t aesKey[32]{};
	mbedtls_aes_context encAes;
	mbedtls_aes_context decAes;
	uint8_t encNonce[16]{};
	uint8_t decNonce[16]{};
	uint8_t encStream[16]{};
	uint8_t decStream[16]{};
	std::size_t encOff = 0;
	std::size_t decOff = 0;
	uint64_t sendCounter = 0;
	uint64_t recvCounter = 0;

	BedrockCryptoImpl()
	{
		mbedtls_ecp_group_init(&grp);
		mbedtls_mpi_init(&d);
		mbedtls_ecp_point_init(&Q);
		mbedtls_entropy_init(&entropy);
		mbedtls_ctr_drbg_init(&drbg);
		mbedtls_aes_init(&encAes);
		mbedtls_aes_init(&decAes);
	}

	~BedrockCryptoImpl()
	{
		mbedtls_ecp_group_free(&grp);
		mbedtls_mpi_free(&d);
		mbedtls_ecp_point_free(&Q);
		mbedtls_entropy_free(&entropy);
		mbedtls_ctr_drbg_free(&drbg);
		mbedtls_aes_free(&encAes);
		mbedtls_aes_free(&decAes);
		std::memset(aesKey, 0, sizeof(aesKey));
	}

	bool ensureRng()
	{
		static const char kPers[] = "OptiCraft_Bedrock_EC384";
		if (keyReady)
			return true;
		return mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
		                             reinterpret_cast<const unsigned char *>(kPers),
		                             sizeof(kPers) - 1) == 0;
	}
};

BedrockCrypto::BedrockCrypto() : impl_(std::make_unique<BedrockCryptoImpl>()) {}
BedrockCrypto::~BedrockCrypto() = default;

bool BedrockCrypto::initKeyPair()
{
	if (!impl_->ensureRng())
		return false;
	if (mbedtls_ecp_group_load(&impl_->grp, MBEDTLS_ECP_DP_SECP384R1) != 0)
		return false;
	if (mbedtls_ecp_gen_keypair(&impl_->grp, &impl_->d, &impl_->Q,
	                            mbedtls_ctr_drbg_random, &impl_->drbg) != 0)
		return false;

	uint8_t pt[97]{};
	std::size_t ptLen = 0;
	if (mbedtls_ecp_point_write_binary(&impl_->grp, &impl_->Q, MBEDTLS_ECP_PF_UNCOMPRESSED,
	                                   &ptLen, pt, sizeof(pt)) != 0 ||
	    ptLen != 97u)
		return false;

	uint8_t spki[120]{};
	std::memcpy(spki, kSecp384r1SpkiPrefix, 23);
	std::memcpy(spki + 23, pt, 97);
	spkiBase64_ = base64Encode(spki, sizeof(spki));
	impl_->keyReady = true;
	return true;
}

bool BedrockCrypto::signJwtEs384(const std::string &headerJson, const std::string &payloadJson,
                                  std::string &jwtOut)
{
	if (!impl_->keyReady && !initKeyPair())
		return false;

	const std::string h64 =
	    base64UrlEncode(reinterpret_cast<const uint8_t *>(headerJson.data()), headerJson.size());
	const std::string p64 =
	    base64UrlEncode(reinterpret_cast<const uint8_t *>(payloadJson.data()), payloadJson.size());
	const std::string signingInput = h64 + "." + p64;

	uint8_t hash48[64]{};
	if (mbedtls_sha512(reinterpret_cast<const uint8_t *>(signingInput.data()),
	                   signingInput.size(), hash48, 1) != 0)
		return false;

	mbedtls_mpi r, s;
	mbedtls_mpi_init(&r);
	mbedtls_mpi_init(&s);
	const int rc = mbedtls_ecdsa_sign(&impl_->grp, &r, &s, &impl_->d, hash48, 48,
	                                  mbedtls_ctr_drbg_random, &impl_->drbg);
	uint8_t rawSig[96]{};
	bool ok = (rc == 0 &&
	           mbedtls_mpi_write_binary(&r, rawSig, 48) == 0 &&
	           mbedtls_mpi_write_binary(&s, rawSig + 48, 48) == 0);
	mbedtls_mpi_free(&r);
	mbedtls_mpi_free(&s);
	if (!ok)
		return false;

	jwtOut = signingInput + "." + base64UrlEncode(rawSig, sizeof(rawSig));
	return true;
}

bool BedrockCrypto::deriveSharedSecretFromSpki(const uint8_t *peerSpkiDer, std::size_t peerLen,
                                               const uint8_t *salt, std::size_t saltLen)
{
	if (!impl_->keyReady && !initKeyPair())
		return false;
	if (peerSpkiDer == nullptr || peerLen < 97 || salt == nullptr)
		return false;

	// Extract raw uncompressed SECP384R1 point (0x04 || X(48) || Y(48)) from SPKI tail
	// or validate via mbedtls_pk_parse_public_key first.
	mbedtls_pk_context pk;
	mbedtls_pk_init(&pk);
	if (mbedtls_pk_parse_public_key(&pk, peerSpkiDer, peerLen) != 0)
	{
		mbedtls_pk_free(&pk);
		return false;
	}
	mbedtls_pk_free(&pk);

	const uint8_t *ptPtr = peerSpkiDer + (peerLen - 97u);
	mbedtls_ecp_point peerQ;
	mbedtls_ecp_point_init(&peerQ);
	mbedtls_mpi z;
	mbedtls_mpi_init(&z);

	bool ok = (mbedtls_ecp_point_read_binary(&impl_->grp, &peerQ, ptPtr, 97u) == 0 &&
	           mbedtls_ecdh_compute_shared(&impl_->grp, &z, &peerQ, &impl_->d,
	                                       mbedtls_ctr_drbg_random, &impl_->drbg) == 0);
	uint8_t zBuf[48]{};
	if (ok)
		ok = (mbedtls_mpi_write_binary(&z, zBuf, sizeof(zBuf)) == 0);

	mbedtls_ecp_point_free(&peerQ);
	mbedtls_mpi_free(&z);
	if (!ok)
		return false;

	std::vector<uint8_t> kdfInput;
	kdfInput.reserve(saltLen + sizeof(zBuf));
	kdfInput.insert(kdfInput.end(), salt, salt + saltLen);
	kdfInput.insert(kdfInput.end(), zBuf, zBuf + sizeof(zBuf));

	if (mbedtls_sha256(kdfInput.data(), kdfInput.size(), impl_->aesKey, 0) != 0)
		return false;

	std::memcpy(impl_->encNonce, impl_->aesKey, 12);
	impl_->encNonce[12] = 0; impl_->encNonce[13] = 0; impl_->encNonce[14] = 0; impl_->encNonce[15] = 2;
	std::memcpy(impl_->decNonce, impl_->encNonce, 16);
	impl_->encOff = 0;
	impl_->decOff = 0;
	impl_->sendCounter = 0;
	impl_->recvCounter = 0;

	if (mbedtls_aes_setkey_enc(&impl_->encAes, impl_->aesKey, 256) != 0 ||
	    mbedtls_aes_setkey_enc(&impl_->decAes, impl_->aesKey, 256) != 0)
		return false;

	encReady_ = true;
	return true;
}

bool BedrockCrypto::initSessionFromHandshakeJwt(const std::string &jwt)
{
	const std::size_t d1 = jwt.find('.');
	const std::size_t d2 = (d1 == std::string::npos) ? std::string::npos : jwt.find('.', d1 + 1);
	if (d1 == std::string::npos || d2 == std::string::npos)
		return false;

	std::vector<uint8_t> hdrRaw, payRaw;
	if (!base64Decode(jwt.substr(0, d1), hdrRaw) ||
	    !base64Decode(jwt.substr(d1 + 1, d2 - d1 - 1), payRaw))
		return false;

	const std::string hdrJson(reinterpret_cast<const char *>(hdrRaw.data()), hdrRaw.size());
	const std::string payJson(reinterpret_cast<const char *>(payRaw.data()), payRaw.size());
	const std::string x5u = extractJsonStringField(hdrJson, "x5u");
	const std::string saltB64 = extractJsonStringField(payJson, "salt");
	if (x5u.empty() || saltB64.empty())
		return false;

	std::vector<uint8_t> spkiDer, salt;
	if (!base64Decode(x5u, spkiDer) || !base64Decode(saltB64, salt))
		return false;
	return deriveSharedSecretFromSpki(spkiDer.data(), spkiDer.size(), salt.data(), salt.size());
}

static void computeBedrockPacketHash8(uint64_t counter, const uint8_t *data, std::size_t len,
                                      const uint8_t key[32], uint8_t out8[8])
{
	uint8_t leCounter[8];
	for (int i = 0; i < 8; ++i)
		leCounter[i] = static_cast<uint8_t>((counter >> (i * 8)) & 0xFFu);

	mbedtls_sha256_context ctx;
	mbedtls_sha256_init(&ctx);
	mbedtls_sha256_starts(&ctx, 0);
	mbedtls_sha256_update(&ctx, leCounter, 8);
	if (data != nullptr && len > 0)
		mbedtls_sha256_update(&ctx, data, len);
	mbedtls_sha256_update(&ctx, key, 32);
	uint8_t digest[32]{};
	mbedtls_sha256_finish(&ctx, digest);
	mbedtls_sha256_free(&ctx);
	std::memcpy(out8, digest, 8);
}

bool BedrockCrypto::encryptPacket(const uint8_t *plain, std::size_t len, std::vector<uint8_t> &out)
{
	if (!encReady_ || plain == nullptr)
		return false;
	std::vector<uint8_t> inBuf(len + 8u);
	if (len > 0)
		std::memcpy(inBuf.data(), plain, len);
	computeBedrockPacketHash8(impl_->sendCounter++, plain, len, impl_->aesKey, inBuf.data() + len);

	out.resize(inBuf.size());
	return mbedtls_aes_crypt_ctr(&impl_->encAes, inBuf.size(), &impl_->encOff,
	                             impl_->encNonce, impl_->encStream,
	                             inBuf.data(), out.data()) == 0;
}

bool BedrockCrypto::decryptPacket(const uint8_t *cipher, std::size_t len, std::vector<uint8_t> &out)
{
	if (!encReady_ || cipher == nullptr || len < 8u)
		return false;
	std::vector<uint8_t> tmp(len);
	if (mbedtls_aes_crypt_ctr(&impl_->decAes, len, &impl_->decOff,
	                          impl_->decNonce, impl_->decStream,
	                          cipher, tmp.data()) != 0)
		return false;

	const std::size_t plainLen = len - 8u;
	uint8_t expected[8]{};
	computeBedrockPacketHash8(impl_->recvCounter++, tmp.data(), plainLen, impl_->aesKey, expected);
	if (std::memcmp(expected, tmp.data() + plainLen, 8) != 0)
		return false;
	out.assign(tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(plainLen));
	return true;
}

#else

struct BedrockCryptoImpl {};
BedrockCrypto::BedrockCrypto() : impl_(std::make_unique<BedrockCryptoImpl>()) {}
BedrockCrypto::~BedrockCrypto() = default;
bool BedrockCrypto::initKeyPair() { return false; }
bool BedrockCrypto::signJwtEs384(const std::string &, const std::string &, std::string &) { return false; }
bool BedrockCrypto::deriveSharedSecretFromSpki(const uint8_t *, std::size_t, const uint8_t *, std::size_t) { return false; }
bool BedrockCrypto::initSessionFromHandshakeJwt(const std::string &) { return false; }
bool BedrockCrypto::encryptPacket(const uint8_t *, std::size_t, std::vector<uint8_t> &) { return false; }
bool BedrockCrypto::decryptPacket(const uint8_t *, std::size_t, std::vector<uint8_t> &) { return false; }

#endif

} // namespace protocol
