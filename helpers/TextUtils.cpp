// TextUtils.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include <cstdio>
#include <cstdlib>

#include "TextUtils.h"

namespace {

const int kDecimal = 10;
const size_t kIntBufferSize = 16;			// enough for a 32 bit integer with its sign

// UTF-8: characters below these limits need 1 and 2 bytes, the others 3
const unsigned kUtf8OneByteLimit = 0x80;
const unsigned kUtf8TwoByteLimit = 0x800;
const unsigned kUtf8TwoByteLead = 0xc0;		// 110xxxxx
const unsigned kUtf8ThreeByteLead = 0xe0;	// 1110xxxx
const unsigned kUtf8Continuation = 0x80;	// 10xxxxxx
const unsigned kUtf8ContinuationBits = 6;
const unsigned kUtf8ContinuationMask = 0x3f;

char utf8Continuation(unsigned bits)
{
	return (char)(kUtf8Continuation | (bits & kUtf8ContinuationMask));
}

}	// namespace

namespace Abadia {

namespace TextUtils {

std::string toString(int value)
{
	char buffer[kIntBufferSize];
	snprintf(buffer, sizeof(buffer), "%d", value);
	return buffer;
}

bool isSpace(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

bool startsWith(const std::string &text, size_t pos, const std::string &token)
{
	return pos <= text.size() && text.compare(pos, token.size(), token) == 0;
}

void appendUtf8(std::string &out, unsigned codePoint)
{
	if (codePoint < kUtf8OneByteLimit) {
		out += (char)codePoint;
	} else if (codePoint < kUtf8TwoByteLimit) {
		out += (char)(kUtf8TwoByteLead | (codePoint >> kUtf8ContinuationBits));
		out += utf8Continuation(codePoint);
	} else {
		out += (char)(kUtf8ThreeByteLead | (codePoint >> (2 * kUtf8ContinuationBits)));
		out += utf8Continuation(codePoint >> kUtf8ContinuationBits);
		out += utf8Continuation(codePoint);
	}
}

std::vector<std::string> split(const std::string &text, char separator)
{
	std::vector<std::string> out;
	size_t start = 0;
	while (true) {
		size_t end = text.find(separator, start);
		out.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
		if (end == std::string::npos) break;
		start = end + 1;
	}
	return out;
}

bool parseIntList(const std::string &text, char separator, std::vector<long> &out)
{
	out.clear();
	size_t i = 0;
	while (i < text.size()) {
		while (i < text.size() && (isSpace(text[i]) || text[i] == separator)) i++;
		if (i >= text.size()) break;
		const char *start = text.c_str() + i;
		char *end = 0;
		long value = strtol(start, &end, kDecimal);
		if (end == start) return false;
		out.push_back(value);
		i = end - text.c_str();
		while (i < text.size() && isSpace(text[i])) i++;
		if (i < text.size() && text[i] != separator) return false;
	}
	return true;
}

}

}
