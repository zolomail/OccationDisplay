#pragma once

#include <Arduino.h>
#include <cctype>
#include <cstdlib>
#include <cstring>

// Minimal zero-allocation-cursor JSON reader used by Occasions and Calendar.
struct JsonCursor {
	const char* p;
	const char* end;

	void skipWs()
	{
		while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
	}

	bool consume(char ch)
	{
		skipWs();
		if (p < end && *p == ch) {
			++p;
			return true;
		}
		return false;
	}

	bool parseString(String& out)
	{
		skipWs();
		if (p >= end || *p != '"') return false;
		++p;
		out = "";
		while (p < end && *p != '"') {
			if (*p == '\\' && p + 1 < end) {
				++p;
				if (*p == 'u' && p + 4 < end) {
					char hex[5] = { p[1], p[2], p[3], p[4], 0 };
					out += static_cast<char>(strtoul(hex, nullptr, 16) & 0xFF);
					p += 5;
				} else {
					out += *p++;
				}
			} else {
				out += *p++;
			}
		}
		if (p >= end || *p != '"') return false;
		++p;
		return true;
	}

	bool parseInt(long& out)
	{
		skipWs();
		if (p >= end) return false;
		char* endptr = nullptr;
		out = strtol(p, &endptr, 10);
		if (endptr == p) return false;
		p = endptr;
		return true;
	}

	bool parseInt64(int64_t& out)
	{
		skipWs();
		if (p >= end) return false;
		char* endptr = nullptr;
		out = strtoll(p, &endptr, 10);
		if (endptr == p) return false;
		p = endptr;
		return true;
	}

	bool parseBool(bool& out)
	{
		skipWs();
		if (p + 4 <= end && strncmp(p, "true", 4) == 0) { p += 4; out = true; return true; }
		if (p + 5 <= end && strncmp(p, "false", 5) == 0) { p += 5; out = false; return true; }
		return false;
	}

	bool skipValue()
	{
		skipWs();
		if (p >= end) return false;
		if (*p == '"') {
			String tmp;
			return parseString(tmp);
		}
		if (*p == '{') {
			++p;
			if (consume('}')) return true;
			while (true) {
				String k;
				if (!parseString(k) || !consume(':') || !skipValue()) return false;
				if (consume(',')) continue;
				return consume('}');
			}
		}
		if (*p == '[') {
			++p;
			if (consume(']')) return true;
			while (true) {
				if (!skipValue()) return false;
				if (consume(',')) continue;
				return consume(']');
			}
		}
		while (p < end && *p != ',' && *p != '}' && *p != ']' && !isspace(static_cast<unsigned char>(*p))) {
			++p;
		}
		return true;
	}
};
