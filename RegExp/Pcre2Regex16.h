#pragma once

#ifndef PCRE2_CODE_UNIT_WIDTH
#define PCRE2_CODE_UNIT_WIDTH 16
#endif

#ifndef PCRE2_STATIC
#define PCRE2_STATIC
#endif

#include <pcre2.h>

struct Pcre2CompileError {
	CString Message;
	int Offset{ -1 };
};

enum class Pcre2MatchStatus {
	NoMatch,
	Match,
	BadUtf,
	MatchLimit,
	DepthLimit,
	Error,
};

class Pcre2Regex16 final {
public:
	bool Compile(PCWSTR pattern, bool caseSensitive, Pcre2CompileError& error);
	void Reset();

	Pcre2MatchStatus IsMatch(PCWSTR subject, CString& errorMessage) const;

private:
	struct CodeDeleter {
		void operator()(pcre2_code_16* code) const noexcept {
			if (code)
				pcre2_code_free_16(code);
		}
	};

	struct MatchDataDeleter {
		void operator()(pcre2_match_data_16* data) const noexcept {
			if (data)
				pcre2_match_data_free_16(data);
		}
	};

	std::unique_ptr<pcre2_code_16, CodeDeleter> _code;
	std::unique_ptr<pcre2_match_data_16, MatchDataDeleter> _matchData;
};

