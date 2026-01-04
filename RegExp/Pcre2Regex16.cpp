#include "pch.h"
#include "Pcre2Regex16.h"

bool Pcre2Regex16::Compile(PCWSTR pattern, bool caseSensitive, Pcre2CompileError& error) {
	Reset();

	if (pattern == nullptr || *pattern == 0) {
		error.Message = L"Pattern is empty.";
		error.Offset = 0;
		return false;
	}

	int errorCode = 0;
	PCRE2_SIZE errorOffset = 0;

	uint32_t options = PCRE2_UTF | PCRE2_UCP;
	if (!caseSensitive)
		options |= PCRE2_CASELESS;

	auto code = pcre2_compile_16(
		(PCRE2_SPTR16)pattern,
		PCRE2_ZERO_TERMINATED,
		options,
		&errorCode,
		&errorOffset,
		nullptr);

	if (!code) {
		PCRE2_UCHAR16 buffer[256]{};
		auto rc = pcre2_get_error_message_16(errorCode, buffer, _countof(buffer));
		if (rc > 0)
			error.Message.Format(L"%s (at offset %llu)", (PCWSTR)buffer, static_cast<unsigned long long>(errorOffset));
		else
			error.Message.Format(L"Regex compile failed (error %d at offset %llu).", errorCode, static_cast<unsigned long long>(errorOffset));

		error.Offset = static_cast<int>(errorOffset);
		return false;
	}

	_code.reset(code);
	_matchData.reset(pcre2_match_data_create_from_pattern_16(_code.get(), nullptr));
	if (!_matchData) {
		error.Message = L"Failed to allocate PCRE2 match data.";
		error.Offset = 0;
		Reset();
		return false;
	}

	return true;
}

void Pcre2Regex16::Reset() {
	_matchData.reset();
	_code.reset();
}

Pcre2MatchStatus Pcre2Regex16::IsMatch(PCWSTR subject, CString& errorMessage) const {
	errorMessage.Empty();

	if (!_code || !_matchData)
		return Pcre2MatchStatus::Error;
	if (subject == nullptr)
		return Pcre2MatchStatus::Error;

	auto rc = pcre2_match_16(
		_code.get(),
		(PCRE2_SPTR16)subject,
		PCRE2_ZERO_TERMINATED,
		0,
		0,
		_matchData.get(),
		nullptr);

	if (rc >= 0)
		return Pcre2MatchStatus::Match;

	switch (rc) {
		case PCRE2_ERROR_NOMATCH:
			return Pcre2MatchStatus::NoMatch;
		case PCRE2_ERROR_BADUTFOFFSET:
		case PCRE2_ERROR_UTF16_ERR1:
		case PCRE2_ERROR_UTF16_ERR2:
		case PCRE2_ERROR_UTF16_ERR3:
			return Pcre2MatchStatus::BadUtf;
		case PCRE2_ERROR_MATCHLIMIT:
			return Pcre2MatchStatus::MatchLimit;
		case PCRE2_ERROR_DEPTHLIMIT:
			return Pcre2MatchStatus::DepthLimit;
		default:
			break;
	}

	PCRE2_UCHAR16 buffer[256]{};
	auto msgRc = pcre2_get_error_message_16(rc, buffer, _countof(buffer));
	if (msgRc > 0)
		errorMessage.Format(L"%s (error %d)", (PCWSTR)buffer, rc);
	else
		errorMessage.Format(L"PCRE2 match failed (error %d).", rc);

	return Pcre2MatchStatus::Error;
}
