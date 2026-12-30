// JsonValue.h
//
//	A value of a JSON document: null, boolean, number, string, array or object.
//	JsonParser reads them from text.
//
/////////////////////////////////////////////////////////////////////////////

#ifndef _JSON_VALUE_H_
#define _JSON_VALUE_H_

#include <string>
#include <vector>

namespace Abadia {

class JsonValue
{
// tipos
public:
	enum Type { NUL, BOOL, NUMBER, STRING, ARRAY, OBJECT };

// campos
public:
	Type type;
	double number;
	bool boolean;
	std::string string;
	std::vector<std::string> keys;		// for OBJECT, parallel to items
	std::vector<JsonValue> items;		// for ARRAY and OBJECT

// methods
public:
	JsonValue();

	bool isBool() const { return type == BOOL; }
	bool isString() const { return type == STRING; }
	bool isArray() const { return type == ARRAY; }
	bool isObject() const { return type == OBJECT; }

	// member of an object, or 0 if there is none with that key
	const JsonValue *get(const std::string &key) const;

	int asInt(int defaultValue = 0) const;
};

}

#endif	// _JSON_VALUE_H_
