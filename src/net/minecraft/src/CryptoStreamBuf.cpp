// From erluza 7b484725 (CryptoStreamBuf): zero-allocation AES-128-CFB8 streambufs.
#include "CryptoStreamBuf.h"

#if PLATFORM_PS2 && defined(PLATFORM_CONSOLE_TLS) && PLATFORM_CONSOLE_TLS

#include "EncryptionAdapter340.h"
#include "java/System.h"
#include "platform/Log.h"

#include <cstring>

CryptoIStreamBuf::CryptoIStreamBuf(std::streambuf *underlying, EncryptionAdapter340 *crypto)
	: underlying_(underlying)
	, crypto_(crypto)
{
	setg(plain_, plain_, plain_);
}

std::streambuf::int_type CryptoIStreamBuf::underflow()
{
	if (gptr() < egptr())
		return traits_type::to_int_type(*gptr());
	if (underlying_ == nullptr || crypto_ == nullptr)
		return traits_type::eof();

	// Block only on the first byte so a short server frame is never stalled waiting
	// to fill the 4 KiB buffer; then bulk-drain whatever is already buffered.
	const int_type first = underlying_->sbumpc();
	if (traits_type::eq_int_type(first, traits_type::eof()))
		return traits_type::eof();
	cipher_[0] = static_cast<uint8_t>(traits_type::to_char_type(first));
	std::size_t got = 1;

	const std::streamsize avail = underlying_->in_avail();
	if (avail > 0)
	{
		const std::size_t want = static_cast<std::size_t>(avail) < (kBufferSize - 1)
			? static_cast<std::size_t>(avail)
			: (kBufferSize - 1);
		const std::streamsize extra = underlying_->sgetn(reinterpret_cast<char *>(cipher_ + 1),
		                                                 static_cast<std::streamsize>(want));
		if (extra > 0)
			got += static_cast<std::size_t>(extra);
	}

	const long_t t0 = System::nanoTime();
	if (!crypto_->decryptBytes(cipher_, reinterpret_cast<uint8_t *>(plain_), got))
		return traits_type::eof();
	const long_t elapsedNs = System::nanoTime() - t0;
#if MC_LOG_LEVEL > 0
	// Point 20 telemetry: log AES-128-CFB8 decryption throughput every 64 KiB
	// to measure CPU cost on the EE read thread (kNetwork=92 vs kMain=96).
	decryptedBytes_ += got;
	decryptedNs_ += elapsedNs > 0 ? static_cast<std::uint64_t>(elapsedNs) : 0u;
	if (decryptedBytes_ >= 64u * 1024u)
	{
		const unsigned long kb = static_cast<unsigned long>(decryptedBytes_ / 1024u);
		const unsigned long ms = static_cast<unsigned long>(decryptedNs_ / 1000000u);
		const unsigned long usPerKb = kb > 0 ? static_cast<unsigned long>((decryptedNs_ / 1000u) / kb) : 0u;
		MC_LOG_INFO("net340", "[cfb8] rx %lu KB in %lu ms (%lu us/KB)\n", kb, ms, usPerKb);
		decryptedBytes_ = 0;
		decryptedNs_ = 0;
	}
#else
	(void)elapsedNs;
#endif

	setg(plain_, plain_, plain_ + got);
	return traits_type::to_int_type(*gptr());
}

CryptoOStreamBuf::CryptoOStreamBuf(std::streambuf *underlying, EncryptionAdapter340 *crypto)
	: underlying_(underlying)
	, crypto_(crypto)
{
	setp(plain_, plain_ + kBufferSize);
}

CryptoOStreamBuf::~CryptoOStreamBuf()
{
	(void)flushBuffer();
}

std::streambuf::int_type CryptoOStreamBuf::overflow(int_type c)
{
	if (!flushBuffer())
		return traits_type::eof();
	if (!traits_type::eq_int_type(c, traits_type::eof()))
	{
		*pptr() = traits_type::to_char_type(c);
		pbump(1);
	}
	return traits_type::not_eof(c);
}

std::streambuf::int_type CryptoOStreamBuf::sync()
{
	if (!flushBuffer())
		return -1;
	return underlying_ != nullptr && underlying_->pubsync() == 0 ? 0 : -1;
}

std::streamsize CryptoOStreamBuf::xsputn(const char_type *s, std::streamsize n)
{
	if (n <= 0 || s == nullptr)
		return 0;
	std::streamsize written = 0;
	while (written < n)
	{
		std::streamsize space = epptr() - pptr();
		if (space == 0)
		{
			if (!flushBuffer())
				return written;
			space = epptr() - pptr();
		}
		const std::streamsize remaining = n - written;
		const std::streamsize chunk = remaining < space ? remaining : space;
		std::memcpy(pptr(), s + written, static_cast<std::size_t>(chunk));
		pbump(static_cast<int>(chunk));
		written += chunk;
	}
	return written;
}

bool CryptoOStreamBuf::flushBuffer()
{
	const std::streamsize count = pptr() - pbase();
	if (count <= 0)
		return true;
	if (underlying_ == nullptr || crypto_ == nullptr)
		return false;

	if (!crypto_->encryptBytes(reinterpret_cast<const uint8_t *>(plain_),
	                           reinterpret_cast<uint8_t *>(cipher_),
	                           static_cast<std::size_t>(count)))
		return false;

	const std::streamsize sent = underlying_->sputn(cipher_, count);
	pbump(-static_cast<int>(count));
	return sent == count;
}

#endif // PLATFORM_PS2 && PLATFORM_CONSOLE_TLS
