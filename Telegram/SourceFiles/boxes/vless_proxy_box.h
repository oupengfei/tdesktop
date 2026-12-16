/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "ui/layers/box_content.h"
#include "ui/widgets/checkbox.h"
#include "rpl/lifetime.h"

#include <QtCore/QString>

#include <memory>

class QWidget;

namespace MTP {
class VlessProxy;
} // namespace MTP

namespace Ui {
class FlatLabel;
class SettingsButton;
class VerticalLayout;
} // namespace Ui

class VlessProxyBox final : public Ui::BoxContent {
public:
	explicit VlessProxyBox(QWidget *parent = nullptr);

protected:
	void prepare() override;

private:
	enum class Mode {
		Official,
		Vless,
	};

	void scheduleRefresh();
	void refresh();
	void refreshSubscription();
	void refreshNodes();
	void refreshStatus();
	void modeChanged(Mode mode);
	void showRenameBox(const QString &id, const QString &name);
	void showImportLinkBox();
	void showImportSubscriptionBox();
	void confirmRemoveSubscription();

	MTP::VlessProxy *_manager = nullptr;
	std::shared_ptr<Ui::RadioenumGroup<Mode>> _modeGroup;
	Ui::VerticalLayout *_inner = nullptr;
	Ui::VerticalLayout *_subscription = nullptr;
	Ui::VerticalLayout *_nodes = nullptr;
	Ui::FlatLabel *_status = nullptr;
	Ui::SettingsButton *_importLink = nullptr;
	QWidget *_officialRadio = nullptr;
	QWidget *_vlessRadio = nullptr;
	rpl::lifetime _lifetime;
	bool _changingMode = false;
	bool _refreshScheduled = false;

};
