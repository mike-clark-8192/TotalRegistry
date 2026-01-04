#pragma once

#include "FindOptions.h"
#include "Pcre2Regex16.h"
#include <wil\resource.h>
#include <mutex>

using RegistrySearcherCallback = std::function<void(PCWSTR, PCWSTR, PCWSTR)>;

enum class RegistrySearcherNotificationType {
	Match,
	BadUtf,
};

struct RegistrySearcher {
	void SetStartKey(PCWSTR startKey);
	void SetOptions(FindOptions options);
	void SetText(PCWSTR text);
	bool Find(RegistrySearcherCallback callback);

	bool Cancel();
	bool Continue();

	bool IsRunning() const;
	bool IsCancelled() const;
	bool WaitForCompletion(DWORD timeout = INFINITE);

	RegistrySearcherNotificationType GetLastNotificationType() const;
	CString GetLastNotificationMessage() const;
	CString GetRegexCompileErrorMessage() const;
	int GetRegexCompileErrorOffset() const;
	CString GetFatalErrorMessage() const;

protected:
	bool FindNextWorker(HKEY hKey, const CString& path);
	bool Notify(PCWSTR path, PCWSTR value, PCWSTR data);
	bool NotifyBadUtf(PCWSTR path, PCWSTR value, PCWSTR details);

private:
	DWORD DoSearch();
	wil::unique_handle _hThread;
	FindOptions _options{ FindOptions::None };
	RegistrySearcherCallback _cb;
	CString _searchText;
	mutable std::mutex _lock;
	CString _startKey;
	wil::unique_handle _hCancelEvent, _hContinueEvent, _hDoneEvent;
	std::atomic<bool> _inProgress{ false };
	std::atomic<bool> _cancel{ false };

	std::unique_ptr<Pcre2Regex16> _regex;
	std::atomic<RegistrySearcherNotificationType> _lastNotificationType{ RegistrySearcherNotificationType::Match };
	CString _lastNotificationMessage;
	CString _regexCompileErrorMessage;
	int _regexCompileErrorOffset{ -1 };
	CString _fatalErrorMessage;
};
