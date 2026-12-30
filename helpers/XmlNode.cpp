// XmlNode.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include "XmlNode.h"

using namespace Abadia;

const std::string *XmlNode::attribute(const std::string &attributeName) const
{
	for (size_t i = 0; i < attributes.size(); i++) {
		if (attributes[i].first == attributeName) return &attributes[i].second;
	}
	return 0;
}

const XmlNode *XmlNode::child(const std::string &childName) const
{
	for (size_t i = 0; i < children.size(); i++) {
		if (children[i].name == childName) return &children[i];
	}
	return 0;
}
