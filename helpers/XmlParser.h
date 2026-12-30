// XmlParser.h
//
//	Minimal XML reader, enough for the maps saved by Tiled (.tmx).
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _XML_PARSER_H_
#define _XML_PARSER_H_

#include <cstddef>
#include <string>

#include "XmlNode.h"

namespace Abadia {

class XmlParser
{
// methods
public:
	// reads the document in text; false if it is not valid, and error says why and where
	static bool parse(const std::string &text, XmlNode &root, std::string &error);

protected:
	explicit XmlParser(const std::string &text);

	bool parseElement(XmlNode &node);
	bool parseAttributes(XmlNode &node, bool &isEmptyElement);
	bool parseContent(XmlNode &node);

	// skips white space, <?...?>, <!--...--> and <!DOCTYPE...>
	void skipMisc();
	void skipPast(const std::string &token);
	void skipSpaces();

	bool nextIs(const std::string &token) const;
	bool fail(const std::string &message);

	// replaces &amp; &lt; &#65; ... by their characters
	static std::string unescape(const std::string &in);
	static bool appendEntity(std::string &out, const std::string &entity);

// campos
protected:
	const std::string &text;
	size_t pos;
	std::string error;
};

}

#endif	// _XML_PARSER_H_
