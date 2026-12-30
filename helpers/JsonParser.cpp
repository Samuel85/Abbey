// JsonParser.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include <cstdlib>

#include "JsonParser.h"
#include "TextUtils.h"

using namespace Abadia;

namespace {

const char *const kTrue = "true";
const char *const kFalse = "false";
const char *const kNull = "null";

const size_t kUnicodeEscapeDigits = 4;		// \uXXXX
const int kHexadecimal = 16;

}	// namespace

JsonParser::JsonParser(const std::string &source) : text(source), pos(0)
{
}

bool JsonParser::parse(const std::string &text, JsonValue &out, std::string &error)
{
	JsonParser parser(text);
	if (parser.parseValue(out)) return true;
	error = parser.error;
	return false;
}

bool JsonParser::fail(const std::string &message)
{
	if (error.empty()) error = message + " at offset " + TextUtils::toString((int)pos);
	return false;
}

void JsonParser::skipSpaces()
{
	while (pos < text.size() && TextUtils::isSpace(text[pos])) pos++;
}

bool JsonParser::accept(const std::string &token)
{
	if (!TextUtils::startsWith(text, pos, token)) return false;
	pos += token.size();
	return true;
}

bool JsonParser::parseValue(JsonValue &value)
{
	skipSpaces();
	if (pos >= text.size()) return fail("unexpected end");
	if (nextIs('{')) return parseObject(value);
	if (nextIs('[')) return parseArray(value);
	if (nextIs('"')) {
		value.type = JsonValue::STRING;
		return parseString(value.string);
	}
	if (accept(kTrue)) {
		value.type = JsonValue::BOOL;
		value.boolean = true;
		return true;
	}
	if (accept(kFalse)) {
		value.type = JsonValue::BOOL;
		value.boolean = false;
		return true;
	}
	if (accept(kNull)) {
		value.type = JsonValue::NUL;
		return true;
	}
	return parseNumber(value);
}

bool JsonParser::parseObject(JsonValue &value)
{
	value.type = JsonValue::OBJECT;
	pos++;		// '{'
	skipSpaces();
	if (accept("}")) return true;
	while (true) {
		skipSpaces();
		std::string key;
		if (!parseString(key)) return false;
		skipSpaces();
		if (!accept(":")) return fail("expected ':'");
		value.keys.push_back(key);
		value.items.push_back(JsonValue());
		if (!parseValue(value.items.back())) return false;
		skipSpaces();
		if (accept(",")) continue;
		if (accept("}")) return true;
		return fail("expected ',' or '}'");
	}
}

bool JsonParser::parseArray(JsonValue &value)
{
	value.type = JsonValue::ARRAY;
	pos++;		// '['
	skipSpaces();
	if (accept("]")) return true;
	while (true) {
		value.items.push_back(JsonValue());
		if (!parseValue(value.items.back())) return false;
		skipSpaces();
		if (accept(",")) continue;
		if (accept("]")) return true;
		return fail("expected ',' or ']'");
	}
}

bool JsonParser::parseNumber(JsonValue &value)
{
	const char *start = text.c_str() + pos;
	char *end = 0;
	value.number = strtod(start, &end);
	if (end == start) return fail("unexpected character");
	value.type = JsonValue::NUMBER;
	pos = end - text.c_str();
	return true;
}

bool JsonParser::parseString(std::string &out)
{
	if (!accept("\"")) return fail("expected string");
	out.clear();
	while (pos < text.size() && text[pos] != '"') {
		char c = text[pos++];
		if (c == '\\' && pos < text.size()) {
			if (!parseEscape(out)) return false;
		} else {
			out += c;
		}
	}
	if (!accept("\"")) return fail("unterminated string");
	return true;
}

// the characters after a backslash
bool JsonParser::parseEscape(std::string &out)
{
	char c = text[pos++];
	switch (c) {
		case 'n': out += '\n'; break;
		case 't': out += '\t'; break;
		case 'r': out += '\r'; break;
		case 'b': out += '\b'; break;
		case 'f': out += '\f'; break;
		case 'u': {
			if (pos + kUnicodeEscapeDigits > text.size()) return fail("bad escape");
			std::string digits = text.substr(pos, kUnicodeEscapeDigits);
			TextUtils::appendUtf8(out, (unsigned)strtoul(digits.c_str(), 0, kHexadecimal));
			pos += kUnicodeEscapeDigits;
			break;
		}
		default: out += c; break;		// \" \\ and \/
	}
	return true;
}
