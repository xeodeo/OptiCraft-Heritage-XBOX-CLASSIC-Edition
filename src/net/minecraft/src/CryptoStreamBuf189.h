#pragma once

// CryptoStreamBuf -- std::streambuf wrappers that apply AES-128-CFB8
// encryption/decryption on top of an underlying socket streambuf.
//
// Used by NetworkManager once the 1.8.9 login encryption handshake completes:
// every subsequent byte (frame VarInt length, packet id, payload) flows
// through the continuous CFB8 stream cipher (key = IV = shared secret).
//
// Clean-room: behavior reproduced from wiki.vg / Minecraft Wiki, implemented
// with mbedtls (project dependency). No ViaVersion code copied.
//
#include <cstdint>
#include <streambuf>
#include <vector>

class EncryptionAdapter_189;

// Input streambuf: decrypts bytes read from the underlying socket streambuf
// before delivering them to std::istream consumers (readVarintStream,
// readExactStream, etc.).
class CryptoIStreamBuf189 : public std::streambuf
{
public:
	CryptoIStreamBuf189(std::streambuf *underlying, EncryptionAdapter_189 *crypto);
	~CryptoIStreamBuf189() override;

protected:
	std::streambuf::int_type underflow() override;

private:
	std::streambuf *underlying_;
	EncryptionAdapter_189 *crypto_;
	std::vector<uint8_t> plain_;   // decrypted bytes ready to deliver
	std::size_t plainPos_ = 0;     // read offset into plain_
};

// Output streambuf: encrypts bytes before writing them to the underlying
// socket streambuf. Accumulates in a buffer and flushes on overflow/sync.
class CryptoOStreamBuf189 : public std::streambuf
{
public:
	CryptoOStreamBuf189(std::streambuf *underlying, EncryptionAdapter_189 *crypto);
	~CryptoOStreamBuf189() override;

protected:
	std::streambuf::int_type overflow(std::streambuf::int_type c) override;
	std::streambuf::int_type sync() override;
	std::streamsize xsputn(const char_type *s, std::streamsize n) override;

private:
	bool flushLocked();

	std::streambuf *underlying_;
	EncryptionAdapter_189 *crypto_;
	std::vector<uint8_t> pending_; // plaintext bytes waiting to be encrypted
};
