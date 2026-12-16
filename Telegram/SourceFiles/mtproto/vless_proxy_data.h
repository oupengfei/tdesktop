/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QByteArray>
#include <QString>
#include <vector>

namespace MTP {

struct VlessNode {
	QString id;
	QString name;
	QString link;
	bool subscription = false;
};

struct VlessData {
	enum class Mode {
		Official,
		Vless,
	};

	Mode mode = Mode::Official;
	std::vector<VlessNode> nodes;
	QString subscriptionUrl;
	QString activeNodeId;
	QString lastNodeId;

	[[nodiscard]] VlessNode *findNode(const QString &id);
	[[nodiscard]] const VlessNode *findNode(const QString &id) const;

	[[nodiscard]] QByteArray serialize() const;
	bool setFromSerialized(const QByteArray &data);
};

struct VlessParseResult {
	std::vector<VlessNode> nodes;
	int skipped = 0;
	QString error;
};

[[nodiscard]] VlessParseResult ParseVlessText(
	const QString &text,
	bool subscription);
[[nodiscard]] VlessParseResult ParseVlessSubscription(
	const QByteArray &content);
[[nodiscard]] QByteArray BuildXrayConfig(
	const VlessNode &node,
	quint16 port,
	QString *error = nullptr);

} // namespace MTP
