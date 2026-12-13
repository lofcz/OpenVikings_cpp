#include "XTextEncoding.h"

#ifdef _WIN32
#include <Windows.h>
#else
#include <cerrno>
#include <iconv.h>
#include <memory>
#endif
#include <climits>
#include <cstring>

namespace NXBasics
{
	namespace
	{
		std::uint32_t legacyCodePage = 1252;

#ifndef _WIN32
		static_assert(sizeof(wchar_t) == 4, "Linux wide strings hold Unicode scalars");

		using Converter = std::unique_ptr<void, decltype(&iconv_close)>;

		Converter OpenConverter(const char* to, const char* from)
		{
			const auto handle = iconv_open(to, from);
			return Converter(handle == reinterpret_cast<iconv_t>(-1) ? nullptr : handle, iconv_close);
		}

		std::wstring DecodeLegacy(const char* text)
		{
			// The engine uses Windows single-byte code pages 1250, 1251 and 1252.
			const auto page = "CP" + std::to_string(legacyCodePage);
			auto remaining = std::strlen(text);
			std::wstring result(remaining, L'\0');
			auto converter = OpenConverter("WCHAR_T", page.c_str());
			if (!converter)
				return {};

			auto* input = const_cast<char*>(text);
			auto* output = reinterpret_cast<char*>(result.data());
			auto available = result.size() * sizeof(wchar_t);
			while (iconv(converter.get(), &input, &remaining, &output, &available) == static_cast<std::size_t>(-1))
			{
				if (errno != EILSEQ || remaining == 0 || available < sizeof(wchar_t))
					return {};
				// Windows preserves undefined CP125x bytes as their corresponding control codes.
				const wchar_t value = static_cast<unsigned char>(*input++);
				--remaining;
				std::memcpy(output, &value, sizeof(value));
				output += sizeof(value);
				available -= sizeof(value);
			}
			result.resize(result.size() - available / sizeof(wchar_t));
			return result;
		}
#endif
	}

	void Text_SetLegacyCodePage(std::uint32_t codePage)
	{
		legacyCodePage = codePage;
	}

	std::uint32_t Text_GetLegacyCodePage()
	{

		return legacyCodePage;
	}

	std::uint32_t Utf8_Decode(const char*& text)
	{
		const auto first = static_cast<unsigned char>(*text);

		if (first == 0)
			return 0;

		++text;

		if (first < 0x80)
			return first;

		const unsigned count = first >= 0xC2 && first <= 0xDF ? 1 : first >= 0xE0 && first <= 0xEF ? 2
		                                                        : first >= 0xF0 && first <= 0xF4   ? 3
		                                                                                           : 0;

		if (count == 0)
			return 0xFFFD;

		std::uint32_t value = first & (0x7Fu >> count);

		for (unsigned index = 0; index < count; ++index)
		{
			const auto byte = static_cast<unsigned char>(text[index]);

			if (byte < 0x80 || byte > 0xBF)
				return 0xFFFD;

			value = (value << 6) | (byte & 0x3F);
		}

		if ((count == 1 && value < 0x80) || (count == 2 && value < 0x800) || (count == 3 && value < 0x10000) || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
			return 0xFFFD;

		text += count;

		return value;
	}

	bool Utf8_IsValid(const char* text)
	{
		if (text == nullptr || *text == 0)
			return true;

#ifdef _WIN32
		return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, nullptr, 0) != 0;
#else
		while (*text)
		{
			const auto* start = text;
			if (Utf8_Decode(text) == 0xFFFD && text - start == 1)
				return false;
		}
		return true;
#endif
	}

	std::string Text_FromWide(const wchar_t* text, std::size_t length)
	{
		if (text == nullptr || length == 0 || length > INT_MAX)
			return { };

#ifdef _WIN32
		const int count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, static_cast<int>(length), nullptr, 0, nullptr, nullptr);

		if (count == 0)
			return { };

		std::string result(count, '\0');
		WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, static_cast<int>(length), result.data(), count, nullptr, nullptr);
#else
		std::string result;
		result.reserve(length);
		for (std::size_t i = 0; i < length; ++i)
		{
			const auto value = static_cast<std::uint32_t>(text[i]);
			if (value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF))
				return {};
			if (value < 0x80)
			{
				result += static_cast<char>(value);
				continue;
			}
			const int trailing = value < 0x800 ? 1 : value < 0x10000 ? 2 : 3;
			const auto prefix = trailing == 1 ? 0xC0 : trailing == 2 ? 0xE0 : 0xF0;
			result += static_cast<char>(prefix | (value >> (6 * trailing)));
			for (int shift = (trailing - 1) * 6; shift >= 0; shift -= 6)
				result += static_cast<char>(0x80 | ((value >> shift) & 0x3F));
		}
#endif
		return result;
	}

	std::wstring Text_ToWide(const char* text)
	{
		if (text == nullptr || *text == 0)
			return { };

#ifdef _WIN32
		const UINT page = Utf8_IsValid(text) ? CP_UTF8 : legacyCodePage;
		const int count = MultiByteToWideChar(page, 0, text, -1, nullptr, 0);

		if (count == 0)
			return { };

		std::wstring result(count, L'\0');
		MultiByteToWideChar(page, 0, text, -1, result.data(), count);
		result.pop_back();
#else
		std::wstring result;
		if (Utf8_IsValid(text))
		{
			while (*text)
				result += static_cast<wchar_t>(Utf8_Decode(text));
		}
		else
			result = DecodeLegacy(text);
#endif

		if (!result.empty() && result.front() == 0xFEFF)
			result.erase(0, 1);

		return result;
	}

	bool Text_TryEncode1252(const std::wstring& text, std::string& bytes)
	{
		bytes.clear();
		if (text.empty())
			return true;
		if (text.size() > INT_MAX)
			return false;

		// One byte per character. Reject substitutions so unsupported text goes
		// through Unicode shaping instead of selecting unrelated atlas glyphs.
		std::string result(text.size(), '\0');
#ifdef _WIN32
		BOOL substituted = FALSE;
		const int count = WideCharToMultiByte(1252, WC_NO_BEST_FIT_CHARS, text.data(), static_cast<int>(text.size()),
			result.data(), static_cast<int>(result.size()), nullptr, &substituted);
		if (!count || substituted)
			return false;
		result.resize(count);
#else
		auto converter = OpenConverter("CP1252", "WCHAR_T");
		if (!converter)
			return false;
		auto* input = reinterpret_cast<char*>(const_cast<wchar_t*>(text.data()));
		auto* output = result.data();
		auto remaining = text.size() * sizeof(wchar_t);
		auto available = result.size();
		if (iconv(converter.get(), &input, &remaining, &output, &available) != 0 || remaining)
			return false;
		result.resize(result.size() - available);
#endif
		bytes.swap(result);
		return true;
	}

	std::string Text_ToUtf8(const char* text)
	{
		if (text == nullptr)
			return { };

		if (Utf8_IsValid(text))
		{
			if (std::strncmp(text, "\xEF\xBB\xBF", 3) == 0)
				text += 3;

			return text;
		}

		const auto wide = Text_ToWide(text);

		return Text_FromWide(wide.data(), wide.size());
	}

	std::string Utf8_Encode(std::uint32_t character)
	{
		if (character == 0 || character > 0x10FFFF || (character >= 0xD800 && character <= 0xDFFF))
			return { };

#ifdef _WIN32
		wchar_t wide[2];

		if (character < 0x10000)
		{
			wide[0] = static_cast<wchar_t>(character);
			return Text_FromWide(wide, 1);
		}

		character -= 0x10000;
		wide[0] = static_cast<wchar_t>(0xD800 + (character >> 10));
		wide[1] = static_cast<wchar_t>(0xDC00 + (character & 0x3FF));

		return Text_FromWide(wide, 2);
#else
		const auto wide = static_cast<wchar_t>(character);
		return Text_FromWide(&wide, 1);
#endif
	}

	std::size_t Utf8_PrefixBytes(const char* text, std::size_t capacity)
	{
		const char* cursor = text;
		std::size_t result = 0;

		while (*cursor != 0)
		{
			Utf8_Decode(cursor);
			const auto length = static_cast<std::size_t>(cursor - text);

			if (length > capacity)
				break;

			result = length;
		}

		return result;
	}

	std::size_t Utf8_Previous(const char* text, std::size_t position)
	{
		if (position == 0)
			return 0;

		--position;

		while (position != 0 && (static_cast<unsigned char>(text[position]) & 0xC0) == 0x80)
			--position;

		return position;
	}

	std::size_t Utf8_Next(const char* text, std::size_t position)
	{
		const char* cursor = text + position;
		Utf8_Decode(cursor);

		return static_cast<std::size_t>(cursor - text);
	}

	void Text_Copy(char* destination, std::size_t capacity, const char* text)
	{
		if (destination == nullptr || capacity == 0)
		{

			return;
		}

		const auto normalized = Text_ToUtf8(text);
		const auto count = Utf8_PrefixBytes(normalized.c_str(), capacity - 1);
		std::memmove(destination, normalized.data(), count);
		std::memset(destination + count, 0, capacity - count);
	}
}
