// Shared lean mbedTLS 3.6.2 configuration for Original Xbox and PS2:
// TLS 1.2 client only (Modrinth texture packs, skins, and Microsoft/Mojang auth).
//
// - Xbox (Pentium III): MBEDTLS_HAVE_ASM enabled, no AES-NI/PadLock/SSE2.
// - PS2 (MIPS R5900): pure C (no x86 asm), MBEDTLS_PLATFORM_MS_TIME_ALT via System::currentTimeMillis.
// - No MBEDTLS_HAVE_TIME_DATE: consoles with a dead RTC battery still validate
//   the CA chain and hostname without failing on 2001/2005 clock dates.
// - Entropy provided by platform hooks (mbedtls_hardware_poll):
//   Xbox -> src/xbox/system/XboxTls.cpp (XNetRandom + rdtsc)
//   PS2  -> src/ps2/network/Ps2TlsEntropy.cpp (from erluza: nanoTime jitter + clock + tid + IP)
#pragma once

// Platform
#ifdef XBOX_PLATFORM
#define MBEDTLS_HAVE_ASM
#endif
// Keep default entropy registration enabled so mbedtls_entropy_init() registers
// mbedtls_hardware_poll (XboxTls.cpp on Xbox, Ps2TlsEntropy.cpp on PS2);
// MBEDTLS_NO_PLATFORM_ENTROPY disables only OS /dev/urandom / CryptGenRandom.
#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT
#define MBEDTLS_DEPRECATED_REMOVED

// Symmetric ciphers and hashes
#define MBEDTLS_AES_C
#define MBEDTLS_AES_ROM_TABLES
#define MBEDTLS_GCM_C
// WHY not on PS2: Modrinth downloads died at random points (311-818 KB) with ssl_read -0x7180 (bad
// record MAC) on the real PS2 (03-12), even with one connection at a time. Poly1305 leans on 64-bit
// multiplies, which the R5900 handles badly; keep PS2 on AES-GCM/CBC (Xbox keeps ChaCha).
#if !defined(PS2_PLATFORM)
#define MBEDTLS_CHACHA20_C
#define MBEDTLS_POLY1305_C
#define MBEDTLS_CHACHAPOLY_C
#endif
#define MBEDTLS_CIPHER_C
#define MBEDTLS_CIPHER_MODE_CBC
#define MBEDTLS_CIPHER_MODE_CFB
// CTR mode for Bedrock AES-256-CTR in erluza's multi-version protocol layer.
#define MBEDTLS_CIPHER_MODE_CTR
#define MBEDTLS_MD_C
#define MBEDTLS_SHA1_C
#define MBEDTLS_SHA224_C
#define MBEDTLS_SHA256_C
#define MBEDTLS_SHA384_C
#define MBEDTLS_SHA512_C

// Public key cryptography
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_RSA_C
#define MBEDTLS_PKCS1_V15
#define MBEDTLS_PKCS1_V21
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_NIST_OPTIM
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
#define MBEDTLS_ECP_DP_SECP384R1_ENABLED
#define MBEDTLS_ECP_DP_CURVE25519_ENABLED
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C

// X.509 certificates
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C
#define MBEDTLS_OID_C
#define MBEDTLS_BASE64_C
#define MBEDTLS_PEM_PARSE_C
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
// Neither Xbox XNet nor PS2 ps2ip declares inet_pton; use mbedTLS's pure-C parser.
#define MBEDTLS_TEST_SW_INET_PTON

// Random number generation
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_CTR_DRBG_C

// TLS 1.2 client
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
#define MBEDTLS_SSL_SERVER_NAME_INDICATION
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_SSL_ENCRYPT_THEN_MAC
#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
#define MBEDTLS_KEY_EXCHANGE_RSA_ENABLED

// Servers may send 16 KB TLS records; our outbound requests are small.
#define MBEDTLS_SSL_IN_CONTENT_LEN 16384
#define MBEDTLS_SSL_OUT_CONTENT_LEN 4096

#define MBEDTLS_ERROR_C
