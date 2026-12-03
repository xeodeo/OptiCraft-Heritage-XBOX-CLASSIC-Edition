#pragma once

#include <string>
#include <utility>
#include <vector>

// From erluza 7b484725: minimal JSON reader/escaper for the Microsoft, Xbox Live,
// XSTS, Minecraft Services, and Mojang Session Server auth endpoints.
namespace AuthJson
{
	class Value
	{
	public:
		enum class Type
		{
			Null,
			Bool,
			Number,
			String,
			Array,
			Object
		};

		Type type = Type::Null;
		bool boolean = false;
		double number = 0.0;
		std::string text;
		std::vector<Value> array;
		std::vector<std::pair<std::string, Value>> object;

		bool isNull() const { return type == Type::Null; }
		bool isString() const { return type == Type::String; }
		bool isNumber() const { return type == Type::Number; }
		bool isObject() const { return type == Type::Object; }

		const Value *member(const std::string &key) const
		{
			if (type != Type::Object)
				return nullptr;
			for (const auto &entry : object)
				if (entry.first == key)
					return &entry.second;
			return nullptr;
		}

		std::string textOr(const std::string &fallback) const
		{
			return type == Type::String ? text : fallback;
		}

		bool numberAsInteger(long long &out) const
		{
			if (type != Type::Number)
				return false;
			out = static_cast<long long>(number);
			return true;
		}
	};

	bool parse(const std::string &document, Value &out);
	std::string escape(const std::string &text);
}
