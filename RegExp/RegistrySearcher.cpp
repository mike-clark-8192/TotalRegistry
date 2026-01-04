#include "pch.h"
#include "RegistrySearcher.h"
#include "Registry.h"
#include "Pcre2Regex16.h"

void RegistrySearcher::SetStartKey(PCWSTR startKey) {
	std::lock_guard locker(_lock);
	_startKey = startKey;
}

void RegistrySearcher::SetOptions(FindOptions options) {
	std::lock_guard locker(_lock);
	_options = options;
}

void RegistrySearcher::SetText(PCWSTR text) {
	std::lock_guard locker(_lock);
	_searchText = text;
}

bool RegistrySearcher::Find(RegistrySearcherCallback callback) {
	ATLASSERT(callback);
	_cb = callback;

	{
		std::lock_guard locker(_lock);
		_lastNotificationType = RegistrySearcherNotificationType::Match;
		_lastNotificationMessage.Empty();
		_regexCompileErrorMessage.Empty();
		_regexCompileErrorOffset = -1;
		_fatalErrorMessage.Empty();
	}

	FindOptions options;
	CString pattern;
	bool caseSensitive = true;
	{
		std::lock_guard locker(_lock);
		options = _options;
		pattern = _searchText;
		caseSensitive = (_options & FindOptions::MatchCase) == FindOptions::MatchCase;
	}

	bool regex = (options & FindOptions::Regex) == FindOptions::Regex;
	if (regex) {
		if (!_regex)
			_regex = std::make_unique<Pcre2Regex16>();

		Pcre2CompileError error;
		if (!_regex->Compile(pattern, caseSensitive, error)) {
			std::lock_guard locker(_lock);
			_regexCompileErrorMessage = error.Message;
			_regexCompileErrorOffset = error.Offset;
			return false;
		}
	}
	else {
		_regex.reset();
	}

	_inProgress = true;
	_cancel = false;
	_hCancelEvent.reset(::CreateEvent(nullptr, TRUE, FALSE, nullptr));
	_hContinueEvent.reset(::CreateEvent(nullptr, FALSE, FALSE, nullptr));
	_hDoneEvent.reset(::CreateEvent(nullptr, TRUE, FALSE, nullptr));

	_hThread.reset(::CreateThread(nullptr, 0, [](auto p) {
		return ((RegistrySearcher*)p)->DoSearch();
		}, this, 0, nullptr));
	::SetThreadPriority(_hThread.get(), THREAD_PRIORITY_LOWEST);

	return true;
}

bool RegistrySearcher::Cancel() {
	if (IsRunning()) {
		::SetEvent(_hCancelEvent.get());
		_inProgress = false;
		return true;
	}
	return false;
}

bool RegistrySearcher::Continue() {
	if (IsRunning()) {
		::SetEvent(_hContinueEvent.get());
		return true;
	}
	return false;
}

bool RegistrySearcher::IsRunning() const {
	return _inProgress.load();
}

bool RegistrySearcher::IsCancelled() const {
	return _cancel.load();
}

bool RegistrySearcher::WaitForCompletion(DWORD timeout) {
	return WAIT_OBJECT_0 == ::WaitForSingleObject(_hDoneEvent.get(), timeout);
}

RegistrySearcherNotificationType RegistrySearcher::GetLastNotificationType() const {
	return _lastNotificationType.load();
}

CString RegistrySearcher::GetLastNotificationMessage() const {
	std::lock_guard locker(_lock);
	return _lastNotificationMessage;
}

CString RegistrySearcher::GetRegexCompileErrorMessage() const {
	std::lock_guard locker(_lock);
	return _regexCompileErrorMessage;
}

int RegistrySearcher::GetRegexCompileErrorOffset() const {
	std::lock_guard locker(_lock);
	return _regexCompileErrorOffset;
}

CString RegistrySearcher::GetFatalErrorMessage() const {
	std::lock_guard locker(_lock);
	return _fatalErrorMessage;
}

bool RegistrySearcher::FindNextWorker(HKEY hKey, const CString& path) {
	if (WAIT_OBJECT_0 == ::WaitForSingleObject(_hCancelEvent.get(), 0)) {
		_cancel = true;
		return false;
	}

	FindOptions options;
	CString search;
	{
		std::lock_guard locker(_lock);
		options = _options;
		search = _searchText;
	}

	bool searchValues = (options & FindOptions::SearchValues) == FindOptions::SearchValues;
	bool searchKeys = (options & FindOptions::SearchKeys) == FindOptions::SearchKeys;
	bool searchData = (options & FindOptions::SearchData) == FindOptions::SearchData;
	bool caseSensitive = (options & FindOptions::MatchCase) == FindOptions::MatchCase;
	bool wholeWords = (options & FindOptions::MatchWholeWords) == FindOptions::MatchWholeWords;
	bool regex = (options & FindOptions::Regex) == FindOptions::Regex;

	if (regex && !_regex) {
		std::lock_guard locker(_lock);
		_fatalErrorMessage = L"Regex search is enabled but no compiled pattern is available.";
		_cancel = true;
		return false;
	}

	if (!regex && !caseSensitive)
		search.MakeUpper();

	auto compare = [&](CString& text) {
		int n = text.Find(search);
		if (n >= 0) {
			return !wholeWords || ((n == 0 || isspace(text[n - 1]) && (n + search.GetLength() == text.GetLength() || isspace(text[n + search.GetLength()]))));
		};
		return false;
	};

	auto setFatal = [&](CString const& message) {
		std::lock_guard locker(_lock);
		_fatalErrorMessage = message;
		_cancel = true;
	};

	auto regexIsMatch = [&](PCWSTR subject, CString const& badUtfMessage) -> bool {
		CString matchError;
		auto status = _regex->IsMatch(subject, matchError);
		switch (status) {
			case Pcre2MatchStatus::Match:
				return true;
			case Pcre2MatchStatus::NoMatch:
				return false;
			case Pcre2MatchStatus::BadUtf:
				NotifyBadUtf(path, nullptr, badUtfMessage);
				return false;
			case Pcre2MatchStatus::MatchLimit:
				setFatal(L"Regex match limit exceeded. The search has been stopped.");
				return false;
			case Pcre2MatchStatus::DepthLimit:
				setFatal(L"Regex depth limit exceeded. The search has been stopped.");
				return false;
			default:
				setFatal(matchError.IsEmpty() ? CString(L"Regex matching failed. The search has been stopped.") : matchError);
				return false;
		}
	};

	if (searchValues || searchData) {
		Registry::EnumKeyValues(hKey, [&](auto type, auto name, auto size) {
			if (WAIT_OBJECT_0 == ::WaitForSingleObject(_hCancelEvent.get(), 0)) {
				_cancel = true;
				return false;
			}

			if (searchValues) {
				if (regex) {
					CString details;
					details.Format(L"Invalid UTF-16 encountered while searching value name '%s'.", name ? name : L"");
					if (regexIsMatch(name ? name : L"", details)) {
						if (Notify(path, name, nullptr))
							return false;
					}
				}
				else {
					CString text(name);
					if (!caseSensitive)
						text.MakeUpper();
					if (compare(text)) {
						if (Notify(path, name, nullptr))
							return false;
					}
				}
			}

			if (_cancel)
				return false;

			if (searchData) {
				if (!regex) {
					if (type == REG_SZ || type == REG_EXPAND_SZ) {
						size += 4 + (size % 2);	// just in case the value is not stored properly in the Registry
						ATLASSERT(size % 2 == 0);
						auto buffer = std::make_unique<WCHAR[]>(size / sizeof(WCHAR));
						if (buffer) {
							::ZeroMemory(buffer.get(), size);
							DWORD bytes = size;
							if (ERROR_SUCCESS == ::RegQueryValueEx(hKey, name, nullptr, nullptr, (BYTE*)buffer.get(), &bytes)) {
								CString text(buffer.get());
								if (!caseSensitive)
									text.MakeUpper();
								if (compare(text)) {
									if (Notify(path, name, buffer.get()))
										return false;
								}
							}
						}
					}
					else if (type == REG_MULTI_SZ) {
						size += 4 + (size % 2);	// just in case the value is not stored properly in the Registry
						ATLASSERT(size % 2 == 0);
						auto buffer = std::make_unique<WCHAR[]>(size / sizeof(WCHAR));
						if (buffer) {
							::ZeroMemory(buffer.get(), size);
							DWORD bytes = size;
							if (ERROR_SUCCESS == ::RegQueryValueEx(hKey, name, nullptr, nullptr, (BYTE*)buffer.get(), &bytes)) {
								for (auto p = buffer.get(); *p; p += wcslen(p) + 1) {
									CString text(p);
									if (!caseSensitive)
										text.MakeUpper();
									if (compare(text)) {
										if (Notify(path, name, buffer.get()))
											return false;
									}
								}
							}
						}
					}
				}
				else {
					// Regex (phase 1): string-typed data only
					if (type == REG_SZ || type == REG_EXPAND_SZ) {
						size += 4 + (size % 2);	// just in case the value is not stored properly in the Registry
						ATLASSERT(size % 2 == 0);
						auto buffer = std::make_unique<WCHAR[]>(size / sizeof(WCHAR));
						if (buffer) {
							::ZeroMemory(buffer.get(), size);
							DWORD bytes = size;
							if (ERROR_SUCCESS == ::RegQueryValueEx(hKey, name, nullptr, nullptr, (BYTE*)buffer.get(), &bytes)) {
								CString details;
								details.Format(L"Invalid UTF-16 encountered while searching data for value '%s'.", name ? name : L"");
								if (regexIsMatch(buffer.get(), details)) {
									if (Notify(path, name, buffer.get()))
										return false;
								}
							}
						}
					}
					else if (type == REG_MULTI_SZ) {
						size += 4 + (size % 2);	// just in case the value is not stored properly in the Registry
						ATLASSERT(size % 2 == 0);
						auto buffer = std::make_unique<WCHAR[]>(size / sizeof(WCHAR));
						if (buffer) {
							::ZeroMemory(buffer.get(), size);
							DWORD bytes = size;
							if (ERROR_SUCCESS == ::RegQueryValueEx(hKey, name, nullptr, nullptr, (BYTE*)buffer.get(), &bytes)) {
								CString details;
								details.Format(L"Invalid UTF-16 encountered while searching data for value '%s'.", name ? name : L"");
								for (auto p = buffer.get(); *p; p += wcslen(p) + 1) {
									if (regexIsMatch(p, details)) {
										if (Notify(path, name, buffer.get()))
											return false;
										break;
									}
									if (_cancel)
										return false;
								}
							}
						}
					}
				}
			}

			return !_cancel;
		});
	}

	if (_cancel)
		return false;

	Registry::EnumSubKeys(hKey, [&](auto name, const auto&) {
		if (WAIT_OBJECT_0 == ::WaitForSingleObject(_hCancelEvent.get(), 0)) {
			_cancel = true;
			return false;
		}
		if (searchKeys) {
			if (regex) {
				CString details;
				details.Format(L"Invalid UTF-16 encountered while searching key name '%s'.", name ? name : L"");
				if (regexIsMatch(name ? name : L"", details)) {
					if (Notify(path + (path.IsEmpty() ? L"" : L"\\") + name, nullptr, nullptr))
						return false;
				}
			}
			else {
				CString text(name);
				if (!caseSensitive)
					text.MakeUpper();
				if (text.Find(search) >= 0) {
					if (Notify(path + (path.IsEmpty() ? L"" : L"\\") + name, nullptr, nullptr))
						return false;
				}
			}
		}
		RegistryKey subKey;
		subKey.Open(hKey, name, KEY_READ);
		if (subKey)
			FindNextWorker(subKey.Get(), path + (path.IsEmpty() ? L"" : L"\\") + name);
		if (_cancel)
			return false;
		return true;
	});

	if (_cancel)
		return false;

	return true;
}

bool RegistrySearcher::NotifyBadUtf(PCWSTR path, PCWSTR value, PCWSTR details) {
	_lastNotificationType = RegistrySearcherNotificationType::BadUtf;
	{
		std::lock_guard locker(_lock);
		_lastNotificationMessage = details ? details : L"Invalid UTF-16 encountered while searching.";
	}

	if (!_cancel)
		_cb(path, value, nullptr);

	HANDLE h[]{ _hCancelEvent.get(), _hContinueEvent.get() };
	if (WAIT_OBJECT_0 == ::WaitForMultipleObjects(_countof(h), h, FALSE, INFINITE)) {
		_cancel = true;
		return true;
	}

	return false;
}

bool RegistrySearcher::Notify(PCWSTR path, PCWSTR name, PCWSTR data) {
	_lastNotificationType = RegistrySearcherNotificationType::Match;
	{
		std::lock_guard locker(_lock);
		_lastNotificationMessage.Empty();
	}

	if (!_cancel)
		_cb(path, name, data);
	HANDLE h[]{ _hCancelEvent.get(), _hContinueEvent.get() };
	if (WAIT_OBJECT_0 == ::WaitForMultipleObjects(_countof(h), h, FALSE, INFINITE)) {
		_cancel = true;
		return true;
	}

	return false;
}

DWORD RegistrySearcher::DoSearch() {
	if ((_options & (FindOptions::SearchStdRegistry | FindOptions::SearchSelected)) == FindOptions::SearchStdRegistry) {
		for (auto key : Registry::Keys) {
			FindNextWorker(key.hKey, key.text);
			if (_cancel)
				break;
		}
	}
	if (!_cancel && (_options & (FindOptions::SearchRealRegistry | FindOptions::SearchSelected)) == FindOptions::SearchRealRegistry) {
		FindNextWorker(Registry::OpenRealRegistryKey(), L"\\REGISTRY");
	}
	if (!_cancel && (_options & FindOptions::SearchSelected) == FindOptions::SearchSelected) {
		FindNextWorker(Registry::OpenKey(_startKey, KEY_READ).Get(), _startKey);
	}

	_cb(nullptr, nullptr, nullptr);
	::SetEvent(_hDoneEvent.get());
	_inProgress = false;

	return 0;
}
