// JsonParser.h
//
//	Minimal JSON reader, enough for the game's data files.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _JSON_PARSER_H_
#define _JSON_PARSER_H_

#include <cstddef>
#include <string>

#include "JsonValue.h"

namespace Abadia {

class JsonParser
{
// methods
public:
	// reads the document in text; false if it is not valid, and error says why and where
	static bool parse(const std::string &text, JsonValue &out, std::string &error);

protected:
	explicit JsonParser(const std::string &text);

	bool parseValue(JsonValue &value);
	bool parseObject(JsonValue &value);
	bool parseArray(JsonValue &value);
	bool parseNumber(JsonValue &value);
	bool parseString(std::string &out);
	bool parseEscape(std::string &out);

	// moves past token if it comes next
	bool accept(const std::string &token);
	bool nextIs(char c) const { return pos < text.size() && text[pos] == c; }
	void skipSpaces();
	bool fail(const std::string &message);

// campos
protected:
	const std::string &text;
	size_t pos;
	std::string error;
};

}

#endif	// _JSON_PARSER_H_
