// TextUtils.h
//
//	Small text helpers shared by the JSON and XML readers and by AssetLoader.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _TEXT_UTILS_H_
#define _TEXT_UTILS_H_

#include <cstddef>
#include <string>
#include <vector>

namespace Abadia {

namespace TextUtils {

	std::string toString(int value);

	bool isSpace(char c);

	// true if text contains token at position pos
	bool startsWith(const std::string &text, size_t pos, const std::string &token);

	// appends a character of the basic multilingual plane to out, encoded as UTF-8
	void appendUtf8(std::string &out, unsigned codePoint);

	std::vector<std::string> split(const std::string &text, char separator);

	// reads integers separated by separator and any white space; false if there is anything else
	bool parseIntList(const std::string &text, char separator, std::vector<long> &out);
}

}

#endif	// _TEXT_UTILS_H_
