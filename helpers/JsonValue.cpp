// JsonValue.cpp
//
/////////////////////////////////////////////////////////////////////////////

#include "JsonValue.h"

using namespace Abadia;

JsonValue::JsonValue() : type(NUL), number(0), boolean(false)
{
}

const JsonValue *JsonValue::get(const std::string &key) const
{
	for (size_t i = 0; i < keys.size(); i++) {
		if (keys[i] == key) return &items[i];
	}
	return 0;
}

int JsonValue::asInt(int defaultValue) const
{
	return type == NUMBER ? (int)number : defaultValue;
}
