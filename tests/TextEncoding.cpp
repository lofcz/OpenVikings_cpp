#include "XTextEncoding.h"

#include <cstdlib>
#include <cstring>

namespace
{
	void Check(bool condition)
	{
		if (!condition)
			std::abort();
	}
}

int main()
{
	using namespace NXBasics;

	Text_SetLegacyCodePage(1250);
	const char* czech = "P\xf8\xedli\x9a \x9elu\x9dou\xe8k\xfd k\xf9\xf2";
	Check(!Utf8_IsValid(czech));
	Check(Text_ToUtf8(czech) == u8"Příliš žluťoučký kůň");
	Check(Text_ToWide(czech) == L"Příliš žluťoučký kůň");

	Text_SetLegacyCodePage(1251);
	Check(Text_ToUtf8("\xcc\xe8\xf0") == u8"Мир");
	Text_SetLegacyCodePage(1252);
	Check(Text_ToUtf8("caf\xe9 \x80") == u8"café €");

	const char* utf8 = u8"Řeka \U0001F30A \uFFFD";
	Check(Utf8_IsValid(utf8));
	const auto wide = Text_ToWide(utf8);
	Check(Text_FromWide(wide.data(), wide.size()) == utf8);
	Check(Text_ToWide(u8"\uFEFFŘeka") == L"Řeka");
	Check(Utf8_Encode(0x1F30A) == u8"\U0001F30A");
	Check(Utf8_Encode(0xD800).empty());
	Check(!Utf8_IsValid("\xC0\xAF"));
	Check(!Utf8_IsValid("\xED\xA0\x80"));
	Check(!Utf8_IsValid("\xF4\x90\x80\x80"));
	Check(!Utf8_IsValid("\xE2\x82"));

	char output[5];
	Text_Copy(output, sizeof(output), u8"čžř");
	Check(std::strcmp(output, u8"čž") == 0);
	Text_Copy(output, sizeof(output), u8"ačž");
	Check(std::strcmp(output, u8"ač") == 0);
	return 0;
}
