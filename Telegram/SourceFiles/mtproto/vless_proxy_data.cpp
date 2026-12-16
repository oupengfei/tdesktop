/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "mtproto/vless_proxy_data.h"

#include "base/qt/qt_string_view.h"

#include <QtCore/QDataStream>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonParseError>
#include <QtCore/QRegularExpression>
#include <QtCore/QUrl>
#include <QtCore/QUrlQuery>
#include <QtCore/QUuid>

namespace MTP {
namespace {

constexpr auto kMaxNodes = 10000;

[[nodiscard]] bool IsUuid(const QString &value) {
	static const auto pattern = QRegularExpression(
		u"^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"_q
		+ u"[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$"_q);
	return pattern.match(value).hasMatch();
}

[[nodiscard]] QString NodeNameFromUrl(const QUrl &url) {
	auto name = url.fragment(QUrl::FullyDecoded);
	const auto query = name.indexOf('?');
	if (query >= 0) {
		name = name.left(query);
	}
	name = name.trimmed();
	if (name.isEmpty()) {
		name = url.host() + ':' + QString::number(url.port());
	}
	return name;
}

[[nodiscard]] bool Truthy(const QString &value) {
	const auto lower = value.trimmed().toLower();
	return (lower == u"1"_q)
		|| (lower == u"true"_q)
		|| (lower == u"yes"_q);
}

[[nodiscard]] QJsonArray SplitList(const QString &value) {
	auto result = QJsonArray();
	for (const auto &part : value.split(QChar(','), Qt::SkipEmptyParts)) {
		const auto trimmed = part.trimmed();
		if (!trimmed.isEmpty()) {
			result.append(trimmed);
		}
	}
	return result;
}

[[nodiscard]] QByteArray Fail(QString *error, const QString &message) {
	if (error) {
		*error = message;
	}
	return {};
}

[[nodiscard]] QByteArray BuildXrayConfigChecked(
		const VlessNode &node,
		quint16 port,
		QString *error) {
	if (error) {
		error->clear();
	}
	const auto link = node.link.trimmed();
	const auto url = QUrl(link, QUrl::TolerantMode);
	if (!url.isValid()
		|| url.scheme().compare(u"vless"_q, Qt::CaseInsensitive) != 0) {
		return Fail(error, u"Invalid VLESS link."_q);
	}
	const auto uuid = url.userName(QUrl::FullyDecoded).trimmed();
	const auto host = url.host(QUrl::FullyDecoded).trimmed();
	const auto parsedPort = url.port();
	if (uuid.isEmpty() || !IsUuid(uuid)) {
		return Fail(error, u"Invalid VLESS UUID."_q);
	}
	if (host.isEmpty()) {
		return Fail(error, u"Invalid VLESS server address."_q);
	}
	if (parsedPort <= 0 || parsedPort > 65535) {
		return Fail(error, u"Invalid VLESS server port."_q);
	}
	if (!port) {
		return Fail(error, u"Invalid local proxy port."_q);
	}

	auto params = QHash<QString, QString>();
	for (const auto &[key, value] : QUrlQuery(url).queryItems(
			QUrl::FullyDecoded)) {
		params.insert(key.toLower(), value);
	}
	const auto value = [&](const QString &name) {
		return params.value(name).trimmed();
	};

	const auto encryption = [&] {
		const auto result = value(u"encryption"_q);
		return result.isEmpty() ? u"none"_q : result;
	}();
	if (encryption != u"none"_q
		&& !encryption.startsWith(u"mlkem768x25519plus."_q)) {
		return Fail(error, u"Unsupported VLESS encryption."_q);
	}

	const auto flow = value(u"flow"_q);
	if (!flow.isEmpty()
		&& flow != u"xtls-rprx-vision"_q
		&& flow != u"xtls-rprx-vision-udp443"_q) {
		return Fail(error, u"Unsupported VLESS flow."_q);
	}

	auto network = value(u"type"_q).toLower();
	if (network.isEmpty()) {
		network = u"tcp"_q;
	}
	if (network == u"raw"_q) {
		network = u"tcp"_q;
	} else if (network == u"websocket"_q) {
		network = u"ws"_q;
	} else if (network == u"splithttp"_q) {
		network = u"xhttp"_q;
	} else if (network == u"mkcp"_q) {
		network = u"kcp"_q;
	}
	const auto networkSupported = (network == u"tcp"_q)
		|| (network == u"ws"_q)
		|| (network == u"grpc"_q)
		|| (network == u"httpupgrade"_q)
		|| (network == u"xhttp"_q);
	if (!networkSupported) {
		return Fail(
			error,
			u"Unsupported VLESS transport: "_q + network);
	}

	auto security = value(u"security"_q).toLower();
	if (security.isEmpty()) {
		security = u"none"_q;
	}
	if (security != u"none"_q
		&& security != u"tls"_q
		&& security != u"reality"_q) {
		return Fail(error, u"Unsupported VLESS security: "_q + security);
	}

	if ((network == u"tcp"_q)
		&& !value(u"headerType"_q).isEmpty()
		&& value(u"headerType"_q).toLower() != u"none"_q) {
		return Fail(error, u"Unsupported VLESS TCP header type."_q);
	}

	auto stream = QJsonObject();
	stream.insert(u"network"_q, network);
	stream.insert(u"security"_q, security);

	if (network == u"ws"_q) {
		auto settings = QJsonObject();
		auto path = value(u"path"_q);
		if (path.isEmpty()) {
			path = u"/"_q;
		}
		settings.insert(u"path"_q, path);
		if (const auto hostHeader = value(u"host"_q); !hostHeader.isEmpty()) {
			settings.insert(u"host"_q, hostHeader);
		}
		stream.insert(u"wsSettings"_q, settings);
	} else if (network == u"grpc"_q) {
		auto settings = QJsonObject();
		if (const auto service = value(u"serviceName"_q); !service.isEmpty()) {
			settings.insert(u"serviceName"_q, service);
		}
		if (const auto authority = value(u"authority"_q); !authority.isEmpty()) {
			settings.insert(u"authority"_q, authority);
		}
		if (value(u"mode"_q).toLower() == u"multi"_q) {
			settings.insert(u"multiMode"_q, true);
		}
		stream.insert(u"grpcSettings"_q, settings);
	} else if (network == u"httpupgrade"_q) {
		auto settings = QJsonObject();
		auto path = value(u"path"_q);
		if (path.isEmpty()) {
			path = u"/"_q;
		}
		settings.insert(u"path"_q, path);
		if (const auto hostHeader = value(u"host"_q); !hostHeader.isEmpty()) {
			settings.insert(u"host"_q, hostHeader);
		}
		stream.insert(u"httpupgradeSettings"_q, settings);
	} else if (network == u"xhttp"_q) {
		auto settings = QJsonObject();
		auto path = value(u"path"_q);
		if (path.isEmpty()) {
			path = u"/"_q;
		}
		settings.insert(u"path"_q, path);
		if (const auto hostHeader = value(u"host"_q); !hostHeader.isEmpty()) {
			settings.insert(u"host"_q, hostHeader);
		}
		if (const auto mode = value(u"mode"_q); !mode.isEmpty()) {
			settings.insert(u"mode"_q, mode);
		}
		if (const auto extra = value(u"extra"_q); !extra.isEmpty()) {
			auto parseError = QJsonParseError();
			const auto parsed = QJsonDocument::fromJson(
				extra.toUtf8(),
				&parseError);
			if (parseError.error != QJsonParseError::NoError
				|| !(parsed.isObject() || parsed.isArray())) {
				return Fail(error, u"Invalid VLESS xHTTP extra."_q);
			}
			if (parsed.isObject()) {
				settings.insert(u"extra"_q, parsed.object());
			} else {
				settings.insert(u"extra"_q, parsed.array());
			}
		}
		stream.insert(u"xhttpSettings"_q, settings);
	}

	const auto sni = value(u"sni"_q);
	const auto serverName = !sni.isEmpty() ? sni : host;
	const auto fingerprint = [&] {
		const auto value = params.value(u"fp"_q).trimmed();
		return value.isEmpty() ? u"chrome"_q : value;
	}();
	if (security == u"tls"_q) {
		auto settings = QJsonObject();
		if (!serverName.isEmpty()) {
			settings.insert(u"serverName"_q, serverName);
		}
		settings.insert(u"fingerprint"_q, fingerprint);
		if (const auto alpn = SplitList(value(u"alpn"_q)); !alpn.isEmpty()) {
			settings.insert(u"alpn"_q, alpn);
		}
		if (Truthy(value(u"allowInsecure"_q))) {
			settings.insert(u"allowInsecure"_q, true);
		}
		if (Truthy(value(u"disableSystemRoot"_q))) {
			settings.insert(u"disableSystemRoot"_q, true);
		}
		if (const auto pcs = value(u"pcs"_q); !pcs.isEmpty()) {
			settings.insert(u"pinnedPeerCertSha256"_q, pcs);
		}
		if (const auto vcn = value(u"vcn"_q); !vcn.isEmpty()) {
			settings.insert(u"verifyPeerCertByName"_q, vcn);
		}
		if (const auto ech = value(u"ech"_q); !ech.isEmpty()) {
			settings.insert(u"echConfigList"_q, ech);
		}
		stream.insert(u"tlsSettings"_q, settings);
	} else if (security == u"reality"_q) {
		auto settings = QJsonObject();
		const auto publicKey = value(u"pbk"_q);
		if (publicKey.isEmpty()) {
			return Fail(error, u"VLESS REALITY public key is missing."_q);
		}
		settings.insert(u"publicKey"_q, publicKey);
		if (!serverName.isEmpty()) {
			settings.insert(u"serverName"_q, serverName);
		}
		settings.insert(u"fingerprint"_q, fingerprint);
		if (const auto shortId = value(u"sid"_q); !shortId.isEmpty()) {
			settings.insert(u"shortId"_q, shortId);
		}
		if (const auto spiderX = value(u"spx"_q); !spiderX.isEmpty()) {
			settings.insert(u"spiderX"_q, spiderX);
		}
		if (const auto mldsa = value(u"pqv"_q); !mldsa.isEmpty()) {
			settings.insert(u"mldsa65Verify"_q, mldsa);
		}
		stream.insert(u"realitySettings"_q, settings);
	}

	auto outboundSettings = QJsonObject();
	outboundSettings.insert(u"address"_q, host);
	outboundSettings.insert(u"port"_q, parsedPort);
	outboundSettings.insert(u"id"_q, uuid);
	outboundSettings.insert(u"encryption"_q, encryption);
	if (!flow.isEmpty()) {
		outboundSettings.insert(u"flow"_q, flow);
	}

	auto outbound = QJsonObject();
	outbound.insert(u"protocol"_q, u"vless"_q);
	outbound.insert(u"settings"_q, outboundSettings);
	outbound.insert(u"streamSettings"_q, stream);

	auto inboundSettings = QJsonObject();
	inboundSettings.insert(u"auth"_q, u"noauth"_q);
	inboundSettings.insert(u"udp"_q, true);
	auto inbound = QJsonObject();
	inbound.insert(u"listen"_q, u"127.0.0.1"_q);
	inbound.insert(u"port"_q, int(port));
	inbound.insert(u"protocol"_q, u"socks"_q);
	inbound.insert(u"settings"_q, inboundSettings);

	auto log = QJsonObject();
	log.insert(u"logLevel"_q, u"none"_q);
	auto inbounds = QJsonArray();
	inbounds.append(inbound);
	auto outbounds = QJsonArray();
	outbounds.append(outbound);
	auto root = QJsonObject();
	root.insert(u"log"_q, log);
	root.insert(u"inbounds"_q, inbounds);
	root.insert(u"outbounds"_q, outbounds);
	return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

} // namespace

VlessNode *VlessData::findNode(const QString &id) {
	const auto i = ranges::find(nodes, id, &VlessNode::id);
	return (i == end(nodes)) ? nullptr : &*i;
}

const VlessNode *VlessData::findNode(const QString &id) const {
	const auto i = ranges::find(nodes, id, &VlessNode::id);
	return (i == end(nodes)) ? nullptr : &*i;
}

QByteArray VlessData::serialize() const {
	auto result = QByteArray();
	{
		auto stream = QDataStream(&result, QIODevice::WriteOnly);
		stream.setVersion(QDataStream::Qt_5_1);
		stream
			<< qint32(1)
			<< qint32(mode == Mode::Vless ? 1 : 0)
			<< subscriptionUrl
			<< activeNodeId
			<< lastNodeId
			<< qint32(nodes.size());
		for (const auto &node : nodes) {
			stream
				<< node.id
				<< node.name
				<< node.link
				<< qint32(node.subscription ? 1 : 0);
		}
	}
	return result;
}

bool VlessData::setFromSerialized(const QByteArray &data) {
	if (data.isEmpty()) {
		*this = VlessData();
		return true;
	}

	auto stream = QDataStream(data);
	stream.setVersion(QDataStream::Qt_5_1);
	auto version = qint32(0);
	auto modeValue = qint32(0);
	auto subscription = QString();
	auto activeNode = QString();
	auto lastNode = QString();
	auto count = qint32(0);
	stream
		>> version
		>> modeValue
		>> subscription
		>> activeNode
		>> lastNode
		>> count;
	if (stream.status() != QDataStream::Ok
		|| version != 1
		|| (modeValue != 0 && modeValue != 1)
		|| count < 0
		|| count > kMaxNodes) {
		return false;
	}

	auto list = std::vector<VlessNode>();
	list.reserve(count);
	for (auto i = 0; i != count; ++i) {
		auto node = VlessNode();
		auto subscribed = qint32(0);
		stream
			>> node.id
			>> node.name
			>> node.link
			>> subscribed;
		if (stream.status() != QDataStream::Ok
			|| (subscribed != 0 && subscribed != 1)
			|| node.id.isEmpty()
			|| node.link.isEmpty()) {
			return false;
		}
		node.subscription = (subscribed == 1);
		list.push_back(std::move(node));
	}
	if (stream.status() != QDataStream::Ok) {
		return false;
	}

	mode = (modeValue == 1) ? Mode::Vless : Mode::Official;
	nodes = std::move(list);
	subscriptionUrl = std::move(subscription);
	activeNodeId = std::move(activeNode);
	lastNodeId = std::move(lastNode);
	return true;
}

VlessParseResult ParseVlessText(
		const QString &text,
		bool subscription) {
	auto result = VlessParseResult();
	auto normalized = text;
	if (normalized.startsWith(QChar(0xFEFF))) {
		normalized.remove(0, 1);
	}
	normalized.replace(u"\r\n"_q, u"\n"_q);
	normalized.replace(u'\r', u'\n');

	auto firstError = QString();
	for (const auto &line : normalized.split(u'\n')) {
		const auto trimmed = line.trimmed();
		if (trimmed.isEmpty() || trimmed.startsWith(u'#')) {
			continue;
		}
		if (!trimmed.startsWith(u"vless://"_q, Qt::CaseInsensitive)) {
			++result.skipped;
			continue;
		}
		const auto url = QUrl(trimmed, QUrl::TolerantMode);
		if (!url.isValid()
			|| url.scheme().compare(u"vless"_q, Qt::CaseInsensitive) != 0) {
			++result.skipped;
			continue;
		}
		auto node = VlessNode();
		node.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
		node.name = NodeNameFromUrl(url);
		node.link = trimmed;
		node.subscription = subscription;
		auto error = QString();
		if (BuildXrayConfigChecked(node, 1080, &error).isEmpty()) {
			++result.skipped;
			if (firstError.isEmpty()) {
				firstError = std::move(error);
			}
			continue;
		}
		result.nodes.push_back(std::move(node));
	}
	if (result.nodes.empty()) {
		result.error = firstError.isEmpty()
			? u"No valid VLESS links found."_q
			: firstError;
	}
	return result;
}

VlessParseResult ParseVlessSubscription(const QByteArray &content) {
	if (content.isEmpty()) {
		return { .error = u"The subscription response is empty."_q };
	}
	const auto text = QString::fromUtf8(content);
	if (text.contains(u"vless://"_q, Qt::CaseInsensitive)) {
		return ParseVlessText(text, true);
	}

	auto clean = content.trimmed();
	clean.replace("\r", "");
	clean.replace("\n", "");
	const auto decode = [](QByteArray value) {
		while (value.size() % 4 != 0) {
			value.append('=');
		}
		return QByteArray::fromBase64(value);
	};
	auto decoded = decode(clean);
	if (!decoded.contains("vless://")) {
		clean.replace('-', '+');
		clean.replace('_', '/');
		decoded = decode(clean);
	}
	if (!decoded.contains("vless://")) {
		return { .error = u"The subscription has no VLESS links."_q };
	}
	return ParseVlessText(QString::fromUtf8(decoded), true);
}

QByteArray BuildXrayConfig(
		const VlessNode &node,
		quint16 port,
		QString *error) {
	return BuildXrayConfigChecked(node, port, error);
}

} // namespace MTP
