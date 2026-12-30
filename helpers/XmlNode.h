// XmlNode.h
//
//	An element of an XML document. XmlParser reads them from text.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _XML_NODE_H_
#define _XML_NODE_H_

#include <string>
#include <utility>
#include <vector>

namespace Abadia {

class XmlNode
{
// campos
public:
	std::string name;
	std::string text;
	std::vector<std::pair<std::string, std::string> > attributes;
	std::vector<XmlNode> children;

// methods
public:
	// value of an attribute, or 0 if the element does not have it
	const std::string *attribute(const std::string &attributeName) const;

	// first child element with that name, or 0
	const XmlNode *child(const std::string &childName) const;
};

}

#endif	// _XML_NODE_H_
