// CryptoStreamBuf.cpp -- see the header for the design contract.
//
// Clean-room AES-128-CFB8 stream wrappers over socket streambufs.
// Implemented with mbedtls; behavior matches wiki.vg Protocol Encryption.
//
#include "CryptoStreamBuf189.h"
#include "EncryptionAdapter_189.h"

#include <cstring>

CryptoIStreamBuf189::CryptoIStreamBuf189(std::streambuf *underlying,
                                   EncryptionAdapter_189 *crypto)
	: underlying_(underlying), crypto_(crypto)
{
	setg(nullptr, nullptr, nullptr);
}

CryptoIStreamBuf189::~CryptoIStreamBuf189() = default;

std::streambuf::int_type CryptoIStreamBuf189::underflow()
{
	// Advance past the bytes the consumer already took from the previous
	// window; underflow only runs once that window is exhausted, so the
	// whole delivered span has been consumed.
	if (eback() != nullptr)
		plainPos_ += static_cast<std::size_t>(gptr() - eback());
	if (plainPos_ < plain_.size())
	{
		setg(reinterpret_cast<char *>(plain_.data() + plainPos_),
		     reinterpret_cast<char *>(plain_.data() + plainPos_),
		     reinterpret_cast<char *>(plain_.data() + plain_.size()));
		return std::char_traits<char>::to_int_type(*gptr());
	}

	// Read a block of ciphertext from the underlying socket streambuf.
	// mbedtls_aes_crypt_cfb8 processes up to 2^32-1 bytes per call; 4 KiB
	// bounds the plaintext window. Only the first byte may block: waiting
	// for a full 4 KiB would stall a frame the server already fully sent
	// (it waits for our reply before producing more).
	static constexpr std::size_t kChunk = 4096;
	uint8_t cipher[kChunk];
	std::size_t got = 0;
	const int first = underlying_->sgetc();
	if (first == std::char_traits<char>::eof())
		return std::char_traits<char>::eof();
	cipher[got++] = static_cast<uint8_t>(first);
	underlying_->sbumpc(); // consume the byte sgetc() delivered
	// Drain whatever else is already buffered, without blocking again.
	std::streamsize buffered = underlying_->in_avail();
	while (got < kChunk && buffered > 0)
	{
		const int c = underlying_->sgetc();
		if (c == std::char_traits<char>::eof())
			break;
		cipher[got++] = static_cast<uint8_t>(c);
		underlying_->sbumpc();
		--buffered;
	}

	// decrypt() APPENDS its output: start from an empty window.
	plain_.clear();
	if (!crypto_->decrypt(cipher, got, plain_) || plain_.empty())
		return std::char_traits<char>::eof();
	plainPos_ = 0;

	setg(reinterpret_cast<char *>(plain_.data()),
	     reinterpret_cast<char *>(plain_.data()),
	     reinterpret_cast<char *>(plain_.data() + plain_.size()));
	return std::char_traits<char>::to_int_type(*gptr());
}

// ---------------------------------------------------------------------------

CryptoOStreamBuf189::CryptoOStreamBuf189(std::streambuf *underlying,
                                   EncryptionAdapter_189 *crypto)
	: underlying_(underlying), crypto_(crypto)
{
	setp(nullptr, nullptr);
}

CryptoOStreamBuf189::~CryptoOStreamBuf189()
{
	(void)sync();
}

std::streambuf::int_type CryptoOStreamBuf189::overflow(std::streambuf::int_type c)
{
	if (c != std::char_traits<char>::eof())
	{
		pending_.push_back(static_cast<uint8_t>(c));
	}
	return flushLocked() ? std::char_traits<char>::not_eof(c)
	                     : std::char_traits<char>::eof();
}

std::streambuf::int_type CryptoOStreamBuf189::sync()
{
	if (!flushLocked())
		return -1;
	if (underlying_ != nullptr && underlying_->pubsync() != 0)
		return -1;
	return 0;
}

std::streamsize CryptoOStreamBuf189::xsputn(const char_type *s, std::streamsize n)
{
	if (n <= 0)
		return 0;
	pending_.insert(pending_.end(),
	                reinterpret_cast<const uint8_t *>(s),
	                reinterpret_cast<const uint8_t *>(s) + static_cast<std::size_t>(n));
	return flushLocked() ? n : 0;
}

bool CryptoOStreamBuf189::flushLocked()
{
	if (underlying_ == nullptr)
		return false;
	if (pending_.empty())
		return true;

	static constexpr std::size_t kChunk = 4096;
	std::size_t offset = 0;
	while (offset < pending_.size())
	{
		std::size_t chunk = pending_.size() - offset;
		if (chunk > kChunk)
			chunk = kChunk;

		// encrypt() APPENDS its output: start from an empty buffer.
		std::vector<uint8_t> cipher;
		if (!crypto_->encrypt(pending_.data() + offset, chunk, cipher))
			return false;

		// Write all ciphertext bytes to the underlying streambuf.
		std::size_t written = 0;
		while (written < cipher.size())
		{
			int r = underlying_->sputc(
				static_cast<char>(cipher[written++]));
			if (r == std::char_traits<char>::eof())
				return false;
		}
		offset += chunk;
	}

	pending_.clear();
	return true;
}
