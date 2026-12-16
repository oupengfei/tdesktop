/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/basic_types.h"
#include "mtproto/mtproto_proxy_data.h"
#include "mtproto/vless_proxy_data.h"
#include "rpl/event_stream.h"

#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;
class QTemporaryDir;

namespace Core {
class SettingsProxy;
} // namespace Core

namespace MTP {

class VlessProxy final {
public:
	VlessProxy(
		Core::SettingsProxy &settings,
		Fn<void(ProxyData was, ProxyData now)> proxyChanged,
		Fn<void()> saveSettings);
	~VlessProxy();

	void startup();

	[[nodiscard]] const VlessData &data() const;
	[[nodiscard]] bool active() const;
	[[nodiscard]] bool busy() const;
	[[nodiscard]] const QString &error() const;
	[[nodiscard]] rpl::producer<> changes() const;

	bool activateNode(const QString &id);
	bool activateLast();
	void stopForOfficial();

	bool addManualLinks(const QString &text);
	bool importSubscription(const QString &url);
	bool updateSubscription();
	bool removeSubscription();
	bool renameNode(const QString &id, const QString &name);
	bool removeNode(const QString &id);
	void abortFetch();

private:
	enum class FetchKind {
		None,
		Import,
		Update,
	};

	[[nodiscard]] ProxyData effectiveProxy() const;
	[[nodiscard]] QProcess *activeProcess() const;

	ProxyData stopVless(bool rememberLast);
	void notifyProxyChange(ProxyData was);
	void notifyChanges();
	void save();

	bool startFetch(const QString &url, FetchKind kind);
	void finishFetch(
		QNetworkReply *reply,
		FetchKind kind,
		const QString &url);

	void stopCore();
	void watchProcess();

	Core::SettingsProxy &_settings;
	Fn<void(ProxyData was, ProxyData now)> _proxyChanged;
	Fn<void()> _saveSettings;

	std::unique_ptr<QProcess> _process;
	std::unique_ptr<QTemporaryDir> _tempDir;
	std::unique_ptr<QNetworkAccessManager> _network;
	QNetworkReply *_subscriptionReply = nullptr;
	QString _pendingSubscriptionUrl;
	QString _error;
	rpl::event_stream<> _changes;
	FetchKind _fetchKind = FetchKind::None;
	bool _subscriptionBusy = false;
	bool _updateHadActiveSubscription = false;
	bool _started = false;
	bool _processStopping = false;
	void *_job = nullptr;

};

} // namespace MTP
