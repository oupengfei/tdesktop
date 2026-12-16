/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "mtproto/vless_proxy.h"

#include "base/qt/qt_string_view.h"
#include "core/core_settings_proxy.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QProcess>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtNetwork/QHostAddress>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

namespace MTP {
namespace {

constexpr auto kStartTimeout = 3000;
constexpr auto kPollInterval = 50;
#ifdef Q_OS_WIN
constexpr auto kCreateNoWindow = 0x08000000u;
#endif

struct StartedCore {
	std::unique_ptr<QProcess> process;
	std::unique_ptr<QTemporaryDir> tempDir;
	QString error;
	quint16 port = 0;
};

#ifdef Q_OS_WIN
[[nodiscard]] void *CreateKillOnCloseJob() {
	const auto job = CreateJobObjectW(nullptr, nullptr);
	if (!job) {
		return nullptr;
	}
	auto limits = JOBOBJECT_EXTENDED_LIMIT_INFORMATION();
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(
			job,
			JobObjectExtendedLimitInformation,
			&limits,
			DWORD(sizeof(limits)))) {
		CloseHandle(job);
		return nullptr;
	}
	return job;
}

void CloseKillOnCloseJob(void *job) {
	if (job) {
		CloseHandle(static_cast<HANDLE>(job));
	}
}

void AssignToJob(void *job, QProcess *process) {
	if (!job) {
		return;
	}
	const auto handle = OpenProcess(
		PROCESS_SET_QUOTA | PROCESS_TERMINATE,
		FALSE,
		DWORD(process->processId()));
	if (!handle) {
		return;
	}
	AssignProcessToJobObject(static_cast<HANDLE>(job), handle);
	CloseHandle(handle);
}
#endif

[[nodiscard]] ProxyData LocalProxy(quint16 port) {
	auto result = ProxyData();
	result.type = ProxyData::Type::Socks5;
	result.host = u"127.0.0.1"_q;
	result.port = port;
	return result;
}

[[nodiscard]] quint16 FindFreePort() {
	auto server = QTcpServer();
	if (!server.listen(QHostAddress::LocalHost, 0)) {
		return 0;
	}
	const auto result = server.serverPort();
	server.close();
	return result;
}

[[nodiscard]] QString XrayExecutable() {
#ifdef Q_OS_WIN
	const auto name = u"xray.exe"_q;
#else
	const auto name = u"xray"_q;
#endif
	return QCoreApplication::applicationDirPath() + u"/xray/"_q + name;
}

void StopProcess(std::unique_ptr<QProcess> &process) {
	if (!process) {
		return;
	}
	if (process->state() != QProcess::NotRunning) {
		process->terminate();
		if (!process->waitForFinished(1000)) {
			process->kill();
			process->waitForFinished(1000);
		}
	}
	process.reset();
}

[[nodiscard]] bool WaitForLocalPort(quint16 port, int timeoutMs) {
	auto timer = QElapsedTimer();
	timer.start();
	while (timer.elapsed() < timeoutMs) {
		auto socket = QTcpSocket();
		socket.connectToHost(QHostAddress::LocalHost, port);
		if (socket.waitForConnected(100)) {
			return true;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(kPollInterval));
	}
	return false;
}

[[nodiscard]] StartedCore StartCore(const VlessNode &node, void *job) {
	auto result = StartedCore();
	result.port = FindFreePort();
	if (!result.port) {
		result.error = u"Unable to pick a local VLESS port."_q;
		return result;
	}
	auto configError = QString();
	const auto config = BuildXrayConfig(node, result.port, &configError);
	if (config.isEmpty()) {
		result.error = configError.isEmpty()
			? u"The VLESS node is invalid."_q
			: configError;
		return result;
	}

	const auto path = XrayExecutable();
	if (!QFileInfo::exists(path)) {
		result.error = u"The VLESS core executable is missing."_q;
		return result;
	}

	result.tempDir = std::make_unique<QTemporaryDir>(
		QDir::tempPath() + u"/tdesktop-vless-XXXXXX"_q);
	if (!result.tempDir->isValid()) {
		result.error = u"Could not create a local VLESS configuration."_q;
		return result;
	}
	const auto configPath = result.tempDir->path() + u"/config.json"_q;
	{
		auto file = QFile(configPath);
		if (!file.open(QIODevice::WriteOnly)) {
			result.error = u"Could not write the local VLESS configuration."_q;
			return result;
		} else if (file.write(config) != config.size()) {
			result.error = u"Could not write the local VLESS configuration."_q;
			return result;
		}
	}

	auto process = std::make_unique<QProcess>();
	process->setProgram(path);
	process->setArguments({
		u"run"_q,
		u"-c"_q,
		configPath,
	});
	process->setWorkingDirectory(QFileInfo(path).absolutePath());
	process->setStandardOutputFile(QProcess::nullDevice());
	process->setStandardErrorFile(QProcess::nullDevice());
#ifdef Q_OS_WIN
	process->setCreateProcessArgumentsModifier(
		[](QProcess::CreateProcessArguments *args) {
			args->flags |= kCreateNoWindow;
		});
#endif
	process->start();
	if (!process->waitForStarted(kStartTimeout)) {
		result.error = u"Could not start the VLESS core."_q;
		process->kill();
		process->waitForFinished(1000);
		return result;
	}
#ifdef Q_OS_WIN
	AssignToJob(job, process.get());
#endif
	if (!WaitForLocalPort(result.port, kStartTimeout)) {
		result.error = u"The VLESS core did not start listening."_q;
		process->kill();
		process->waitForFinished(1000);
		return result;
	}
	QFile::remove(configPath);
	result.process = std::move(process);
	return result;
}

[[nodiscard]] bool ValidSubscriptionUrl(const QString &url) {
	const auto parsed = QUrl(url, QUrl::TolerantMode);
	if (!parsed.isValid() || parsed.host().isEmpty()) {
		return false;
	}
	const auto scheme = parsed.scheme().toLower();
	return (scheme == u"http"_q) || (scheme == u"https"_q);
}

} // namespace

VlessProxy::VlessProxy(
	Core::SettingsProxy &settings,
	Fn<void(ProxyData was, ProxyData now)> proxyChanged,
	Fn<void()> saveSettings)
: _settings(settings)
, _proxyChanged(std::move(proxyChanged))
, _saveSettings(std::move(saveSettings)) {
}

VlessProxy::~VlessProxy() {
	abortFetch();
	_network.reset();
	stopCore();
#ifdef Q_OS_WIN
	CloseKillOnCloseJob(_job);
	_job = nullptr;
#endif
}

void VlessProxy::startup() {
	if (_started) {
		return;
	}
	_started = true;

#ifdef Q_OS_WIN
	_job = CreateKillOnCloseJob();
#endif

	auto &vless = _settings.vless();
	if (vless.mode != VlessData::Mode::Vless) {
		_settings.setVlessRuntimeProxy(ProxyData());
		return;
	}
	const auto node = vless.findNode(vless.activeNodeId);
	if (!node) {
		vless.mode = VlessData::Mode::Official;
		vless.activeNodeId.clear();
		_settings.setVlessRuntimeProxy(ProxyData());
		_error = u"The active VLESS node is no longer available."_q;
		save();
		return;
	}

	const auto started = StartCore(*node, _job);
	_error = started.error;
	if (!started.port) {
		vless.mode = VlessData::Mode::Official;
		vless.activeNodeId.clear();
		_settings.setVlessRuntimeProxy(ProxyData());
		save();
		return;
	}
	_settings.setVlessRuntimeProxy(LocalProxy(started.port));
	if (started.process) {
		_process = std::move(started.process);
		_tempDir = std::move(started.tempDir);
		watchProcess();
	}
}

const VlessData &VlessProxy::data() const {
	return _settings.vless();
}

bool VlessProxy::active() const {
	return _settings.isVlessMode();
}

bool VlessProxy::busy() const {
	return _subscriptionBusy;
}

const QString &VlessProxy::error() const {
	return _error;
}

rpl::producer<> VlessProxy::changes() const {
	return _changes.events();
}

ProxyData VlessProxy::effectiveProxy() const {
	return _settings.activeProxyEnabled()
		? _settings.activeProxy()
		: ProxyData();
}

QProcess *VlessProxy::activeProcess() const {
	return (_process && _process->state() == QProcess::Running)
		? _process.get()
		: nullptr;
}

ProxyData VlessProxy::stopVless(bool rememberLast) {
	const auto was = effectiveProxy();
	auto &vless = _settings.vless();
	if (rememberLast
		&& vless.mode == VlessData::Mode::Vless
		&& vless.findNode(vless.activeNodeId)) {
		vless.lastNodeId = vless.activeNodeId;
	}
	stopCore();
	vless.mode = VlessData::Mode::Official;
	vless.activeNodeId.clear();
	_settings.setVlessRuntimeProxy(ProxyData());
	return was;
}

void VlessProxy::notifyProxyChange(ProxyData was) {
	if (_proxyChanged) {
		_proxyChanged(std::move(was), effectiveProxy());
	}
	notifyChanges();
}

void VlessProxy::notifyChanges() {
	_changes.fire({});
}

void VlessProxy::save() {
	if (_saveSettings) {
		_saveSettings();
	}
}

void VlessProxy::stopCore() {
	_processStopping = true;
	StopProcess(_process);
	_processStopping = false;
	_tempDir.reset();
}

void VlessProxy::watchProcess() {
	if (!_process) {
		return;
	}
	const auto process = _process.get();
	QObject::connect(
		process,
		&QProcess::finished,
		process,
		[this, process] {
			QTimer::singleShot(0, process, [this, process] {
				if (_processStopping || _process.get() != process) {
					return;
				}
				_error = u"The VLESS core stopped unexpectedly."_q;
				notifyChanges();
			});
		});
}

bool VlessProxy::activateNode(const QString &id) {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	const auto node = vless.findNode(id);
	if (!node) {
		_error = u"The VLESS node was not found."_q;
		notifyChanges();
		return false;
	}
	if (vless.mode == VlessData::Mode::Vless
		&& vless.activeNodeId == id
		&& activeProcess()) {
		_error.clear();
		notifyChanges();
		return true;
	}

	const auto started = StartCore(*node, _job);
	if (!started.process) {
		_error = started.error;
		notifyChanges();
		return false;
	}

	const auto was = effectiveProxy();
	auto oldProcess = std::move(_process);
	auto oldTemp = std::move(_tempDir);
	_process = std::move(started.process);
	_tempDir = std::move(started.tempDir);
	vless.mode = VlessData::Mode::Vless;
	vless.activeNodeId = id;
	_settings.setVlessRuntimeProxy(LocalProxy(started.port));
	_error.clear();
	watchProcess();

	if (oldProcess) {
		_processStopping = true;
		StopProcess(oldProcess);
		_processStopping = false;
	}
	oldTemp.reset();
	save();
	notifyProxyChange(was);
	return true;
}

bool VlessProxy::activateLast() {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	if (vless.lastNodeId.isEmpty()) {
		_error = u"No previously selected VLESS node."_q;
		notifyChanges();
		return false;
	}
	if (!vless.findNode(vless.lastNodeId)) {
		vless.lastNodeId.clear();
		_error = u"The previously selected VLESS node was deleted."_q;
		save();
		notifyChanges();
		return false;
	}
	return activateNode(vless.lastNodeId);
}

void VlessProxy::stopForOfficial() {
	if (!_settings.isVlessMode() && !_process) {
		return;
	}
	stopVless(true);
	_error.clear();
	save();
	notifyChanges();
}

bool VlessProxy::addManualLinks(const QString &text) {
	if (_subscriptionBusy) {
		return false;
	}
	auto parsed = ParseVlessText(text, false);
	if (parsed.nodes.empty()) {
		_error = parsed.error.isEmpty()
			? u"No valid VLESS links found."_q
			: parsed.error;
		notifyChanges();
		return false;
	}
	auto &vless = _settings.vless();
	for (auto &node : parsed.nodes) {
		vless.nodes.push_back(std::move(node));
	}
	_error.clear();
	save();
	notifyChanges();
	return true;
}

bool VlessProxy::importSubscription(const QString &url) {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	if (!vless.subscriptionUrl.isEmpty()) {
		_error = u"A subscription is already imported."_q;
		notifyChanges();
		return false;
	}
	if (!ValidSubscriptionUrl(url)) {
		_error = u"The subscription URL is invalid."_q;
		notifyChanges();
		return false;
	}
	return startFetch(url.trimmed(), FetchKind::Import);
}

bool VlessProxy::updateSubscription() {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	if (vless.subscriptionUrl.isEmpty()) {
		_error = u"No subscription is imported."_q;
		notifyChanges();
		return false;
	}
	const auto active = vless.findNode(vless.activeNodeId);
	_updateHadActiveSubscription = (vless.mode == VlessData::Mode::Vless)
		&& active
		&& active->subscription;

	vless.nodes.erase(
		std::remove_if(
			vless.nodes.begin(),
			vless.nodes.end(),
			[](const VlessNode &node) { return node.subscription; }),
		vless.nodes.end());
	vless.lastNodeId.clear();
	_error.clear();
	save();
	notifyChanges();

	if (!startFetch(vless.subscriptionUrl, FetchKind::Update)) {
		_updateHadActiveSubscription = false;
		return false;
	}
	return true;
}

bool VlessProxy::removeSubscription() {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	if (vless.subscriptionUrl.isEmpty()) {
		return false;
	}
	const auto active = vless.findNode(vless.activeNodeId);
	const auto activeSubscription = (vless.mode == VlessData::Mode::Vless)
		&& active
		&& active->subscription;
	auto was = ProxyData();
	if (activeSubscription) {
		was = effectiveProxy();
		stopVless(false);
	}
	vless.nodes.erase(
		std::remove_if(
			vless.nodes.begin(),
			vless.nodes.end(),
			[](const VlessNode &node) { return node.subscription; }),
		vless.nodes.end());
	vless.subscriptionUrl.clear();
	if (!vless.findNode(vless.lastNodeId)) {
		vless.lastNodeId.clear();
	}
	if (!vless.findNode(vless.activeNodeId)) {
		vless.activeNodeId.clear();
	}
	_error.clear();
	save();
	notifyChanges();
	if (activeSubscription) {
		notifyProxyChange(was);
	}
	return true;
}

bool VlessProxy::renameNode(const QString &id, const QString &name) {
	if (_subscriptionBusy) {
		return false;
	}
	auto trimmed = name.trimmed();
	if (trimmed.isEmpty()) {
		_error = u"The VLESS node name is empty."_q;
		notifyChanges();
		return false;
	}
	auto node = _settings.vless().findNode(id);
	if (!node) {
		_error = u"The VLESS node was not found."_q;
		notifyChanges();
		return false;
	}
	if (node->name == trimmed) {
		return true;
	}
	node->name = std::move(trimmed);
	_error.clear();
	save();
	notifyChanges();
	return true;
}

bool VlessProxy::removeNode(const QString &id) {
	if (_subscriptionBusy) {
		return false;
	}
	auto &vless = _settings.vless();
	if (!vless.findNode(id)) {
		_error = u"The VLESS node was not found."_q;
		notifyChanges();
		return false;
	}
	const auto active = (vless.mode == VlessData::Mode::Vless)
		&& (vless.activeNodeId == id);
	auto was = ProxyData();
	if (active) {
		was = effectiveProxy();
		stopVless(false);
	}
	vless.nodes.erase(
		std::remove_if(
			vless.nodes.begin(),
			vless.nodes.end(),
			[&](const VlessNode &node) { return node.id == id; }),
		vless.nodes.end());
	if (vless.lastNodeId == id) {
		vless.lastNodeId.clear();
	}
	_error.clear();
	save();
	notifyChanges();
	if (active) {
		notifyProxyChange(was);
	}
	return true;
}

bool VlessProxy::startFetch(const QString &url, FetchKind kind) {
	if (!_network) {
		_network = std::make_unique<QNetworkAccessManager>();
	}
	if (_subscriptionReply) {
		return false;
	}
	_pendingSubscriptionUrl = url;
	_fetchKind = kind;
	_subscriptionBusy = true;
	_error.clear();
	auto request = QNetworkRequest(QUrl(url));
	request.setAttribute(
		QNetworkRequest::RedirectPolicyAttribute,
		QNetworkRequest::NoLessSafeRedirectPolicy);
	_subscriptionReply = _network->get(request);
	const auto reply = _subscriptionReply;
	QObject::connect(
		reply,
		&QNetworkReply::finished,
		reply,
		[this, reply, kind, url] {
			finishFetch(reply, kind, url);
		});
	notifyChanges();
	return true;
}

void VlessProxy::finishFetch(
		QNetworkReply *reply,
		FetchKind kind,
		const QString &url) {
	if (_subscriptionReply != reply) {
		reply->deleteLater();
		return;
	}
	_subscriptionReply = nullptr;
	_subscriptionBusy = false;
	_fetchKind = FetchKind::None;
	_pendingSubscriptionUrl.clear();
	const auto data = reply->readAll();
	const auto httpStatus = reply->attribute(
		QNetworkRequest::HttpStatusCodeAttribute).toInt();
	const auto failed = (reply->error() != QNetworkReply::NoError)
		|| (httpStatus != 0 && (httpStatus < 200 || httpStatus >= 300));
	reply->deleteLater();

	auto changedProxy = false;
	auto was = ProxyData();
	const auto stopBridge = [&] {
		if (kind == FetchKind::Update && _updateHadActiveSubscription) {
			was = effectiveProxy();
			stopVless(false);
			changedProxy = true;
		}
		_updateHadActiveSubscription = false;
	};

	auto failedWithError = [&](const QString &error) {
		if (kind == FetchKind::Update) {
			_settings.vless().lastNodeId.clear();
		}
		_error = error;
		stopBridge();
		save();
		notifyChanges();
		if (changedProxy && _proxyChanged) {
			_proxyChanged(std::move(was), effectiveProxy());
		}
	};

	if (failed) {
		failedWithError(u"Could not download the subscription."_q);
		return;
	}
	auto parsed = ParseVlessSubscription(data);
	if (parsed.nodes.empty()) {
		failedWithError(parsed.error.isEmpty()
			? u"The subscription has no VLESS links."_q
			: parsed.error);
		return;
	}

	auto &vless = _settings.vless();
	if (kind == FetchKind::Import) {
		vless.subscriptionUrl = url;
	}
	for (auto &node : parsed.nodes) {
		vless.nodes.push_back(std::move(node));
	}
	_error.clear();
	stopBridge();
	save();
	notifyChanges();
	if (changedProxy && _proxyChanged) {
		_proxyChanged(std::move(was), effectiveProxy());
	}
}

void VlessProxy::abortFetch() {
	if (_subscriptionReply) {
		const auto reply = _subscriptionReply;
		_subscriptionReply = nullptr;
		reply->abort();
	}
	_subscriptionBusy = false;
	_fetchKind = FetchKind::None;
	_pendingSubscriptionUrl.clear();
}

} // namespace MTP
