// XmlParser.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include <cstdlib>

#include "TextUtils.h"
#include "XmlParser.h"

using namespace Abadia;

namespace {

const std::string kCommentStart = "<!--";
const std::string kCommentEnd = "-->";
const std::string kInstructionStart = "<?";
const std::string kInstructionEnd = "?>";
const std::string kDeclarationStart = "<!";
const std::string kCdataStart = "<![CDATA[";
const std::string kCdataEnd = "]]>";
const std::string kEndTagStart = "</";
const std::string kEmptyTagEnd = "/>";
const std::string kTagStart = "<";
const std::string kTagEnd = ">";

const int kDecimal = 10;
const int kHexadecimal = 16;

}	// namespace

XmlParser::XmlParser(const std::string &source) : text(source), pos(0)
{
}

bool XmlParser::parse(const std::string &text, XmlNode &root, std::string &error)
{
	XmlParser parser(text);
	parser.skipMisc();
	if (parser.parseElement(root)) return true;
	error = parser.error;
	return false;
}

bool XmlParser::fail(const std::string &message)
{
	if (error.empty()) error = message + " at offset " + TextUtils::toString((int)pos);
	return false;
}

bool XmlParser::nextIs(const std::string &token) const
{
	return TextUtils::startsWith(text, pos, token);
}

void XmlParser::skipSpaces()
{
	while (pos < text.size() && TextUtils::isSpace(text[pos])) pos++;
}

void XmlParser::skipPast(const std::string &token)
{
	size_t end = text.find(token, pos);
	pos = end == std::string::npos ? text.size() : end + token.size();
}

void XmlParser::skipMisc()
{
	while (true) {
		skipSpaces();
		if (nextIs(kCommentStart)) skipPast(kCommentEnd);
		else if (nextIs(kInstructionStart)) skipPast(kInstructionEnd);
		else if (nextIs(kDeclarationStart)) skipPast(kTagEnd);
		else return;
	}
}

bool XmlParser::parseElement(XmlNode &node)
{
	if (!nextIs(kTagStart)) return fail("expected '<'");
	pos += kTagStart.size();
	size_t start = pos;
	while (pos < text.size() && !TextUtils::isSpace(text[pos]) && text[pos] != '>' && text[pos] != '/') pos++;
	node.name = text.substr(start, pos - start);

	bool isEmptyElement = false;
	if (!parseAttributes(node, isEmptyElement)) return false;
	return isEmptyElement || parseContent(node);
}

// reads up to the end of the start tag; isEmptyElement: it was <name ... />
bool XmlParser::parseAttributes(XmlNode &node, bool &isEmptyElement)
{
	while (true) {
		skipSpaces();
		if (pos >= text.size()) return fail("unterminated tag");
		if (text[pos] == '/') {
			if (!nextIs(kEmptyTagEnd)) return fail("bad tag end");
			pos += kEmptyTagEnd.size();
			isEmptyElement = true;
			return true;
		}
		if (nextIs(kTagEnd)) {
			pos += kTagEnd.size();
			isEmptyElement = false;
			return true;
		}

		size_t start = pos;
		while (pos < text.size() && text[pos] != '=' && !TextUtils::isSpace(text[pos])) pos++;
		std::string key = text.substr(start, pos - start);
		skipSpaces();
		if (pos >= text.size() || text[pos] != '=') return fail("expected '='");
		pos++;
		skipSpaces();
		if (pos >= text.size() || (text[pos] != '"' && text[pos] != '\'')) return fail("expected quote");
		char quote = text[pos++];
		size_t end = text.find(quote, pos);
		if (end == std::string::npos) return fail("unterminated attribute");
		node.attributes.push_back(std::make_pair(key, unescape(text.substr(pos, end - pos))));
		pos = end + 1;
	}
}

// reads the text and the children of an element, and its end tag
bool XmlParser::parseContent(XmlNode &node)
{
	while (true) {
		size_t tag = text.find(kTagStart, pos);
		if (tag == std::string::npos) return fail("missing end tag");
		node.text += unescape(text.substr(pos, tag - pos));
		pos = tag;

		if (nextIs(kEndTagStart)) {
			size_t end = text.find(kTagEnd, pos);
			if (end == std::string::npos) return fail("bad end tag");
			pos = end + kTagEnd.size();
			return true;
		}
		if (nextIs(kCommentStart)) {
			skipPast(kCommentEnd);
			continue;
		}
		if (nextIs(kInstructionStart)) {
			skipPast(kInstructionEnd);
			continue;
		}
		if (nextIs(kCdataStart)) {
			size_t start = pos + kCdataStart.size();
			size_t end = text.find(kCdataEnd, start);
			if (end == std::string::npos) return fail("unterminated CDATA");
			node.text += text.substr(start, end - start);
			pos = end + kCdataEnd.size();
			continue;
		}
		node.children.push_back(XmlNode());
		if (!parseElement(node.children.back())) return false;
	}
}

std::string XmlParser::unescape(const std::string &in)
{
	std::string out;
	for (size_t i = 0; i < in.size(); i++) {
		size_t end = in[i] == '&' ? in.find(';', i) : std::string::npos;
		if (end == std::string::npos) {
			out += in[i];
			continue;
		}
		// unknown entities are kept as they are
		if (!appendEntity(out, in.substr(i + 1, end - i - 1))) out += in.substr(i, end - i + 1);
		i = end;
	}
	return out;
}

// entity: the text between '&' and ';'
bool XmlParser::appendEntity(std::string &out, const std::string &entity)
{
	if (entity == "amp") out += '&';
	else if (entity == "lt") out += '<';
	else if (entity == "gt") out += '>';
	else if (entity == "quot") out += '"';
	else if (entity == "apos") out += '\'';
	else if (!entity.empty() && entity[0] == '#') {
		// &#65; or &#x41;
		bool isHexadecimal = entity.size() > 1 && (entity[1] == 'x' || entity[1] == 'X');
		const char *digits = entity.c_str() + (isHexadecimal ? 2 : 1);
		TextUtils::appendUtf8(out, (unsigned)strtoul(digits, 0, isHexadecimal ? kHexadecimal : kDecimal));
	} else {
		return false;
	}
	return true;
}
