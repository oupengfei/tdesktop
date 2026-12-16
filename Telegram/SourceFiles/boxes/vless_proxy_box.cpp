/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "boxes/vless_proxy_box.h"

#include "base/invoke_queued.h"
#include "base/unique_qptr.h"
#include "core/application.h"
#include "core/core_settings.h"
#include "lang/lang_keys.h"
#include "mtproto/vless_proxy.h"
#include "rpl/producer.h"
#include "rpl/range.h"
#include "settings/settings_common.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/widgets/labels.h"
#include "ui/widgets/popup_menu.h"
#include "ui/wrap/vertical_layout.h"
#include "ui/vertical_list.h"

#include "styles/style_boxes.h"
#include "styles/style_connection_box.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <QtCore/QUrl>
#include <QtGui/QContextMenuEvent>

namespace {

[[nodiscard]] QString NodeButtonText(const MTP::VlessNode &node, bool active) {
	auto result = QString();
	if (active) {
		result += u"\u2022 "_q;
	}
	result += node.name;
	result += u" \u00b7 "_q;
	result += node.subscription
		? tr::lng_vless_source_subscription(tr::now)
		: tr::lng_vless_source_manual(tr::now);
	const auto url = QUrl(node.link, QUrl::TolerantMode);
	if (url.isValid() && !url.host().isEmpty()) {
		result += u" \u00b7 "_q;
		result += url.host();
		if (url.port() > 0) {
			result += u":"_q;
			result += QString::number(url.port());
		}
	}
	return result;
}

class VlessNodeButton final : public Ui::SettingsButton {
public:
	VlessNodeButton(
		QWidget *parent,
		const QString &text,
		Fn<void()> rename,
		Fn<void()> remove)
	: SettingsButton(parent, rpl::single(text), st::settingsButton)
	, _rename(std::move(rename))
	, _remove(std::move(remove)) {
	}

protected:
	void contextMenuEvent(QContextMenuEvent *e) override {
		e->accept();
		_menu = base::make_unique_q<Ui::PopupMenu>(
			this,
			st::popupMenuWithIcons);
		_menu->addAction(
			tr::lng_proxy_menu_edit(tr::now),
			_rename,
			&st::menuIconEdit);
		_menu->addAction(
			tr::lng_proxy_menu_delete(tr::now),
			_remove,
			&st::menuIconDelete);
		_menu->popup(e->globalPos());
	}

private:
	Fn<void()> _rename;
	Fn<void()> _remove;
	base::unique_qptr<Ui::PopupMenu> _menu;

};

} // namespace

VlessProxyBox::VlessProxyBox(QWidget*) {
}

void VlessProxyBox::prepare() {
	setTitle(tr::lng_vless_proxy());
	addButton(tr::lng_close(), [=] { closeBox(); });
	setDimensions(st::boxWideWidth, st::boxMaxListHeight);

	_manager = Core::App().vlessProxy();
	if (!_manager) {
		return;
	}

	auto wrap = object_ptr<Ui::VerticalLayout>(this);
	const auto inner = wrap.data();
	_inner = inner;

	Ui::AddSkip(inner);

	_modeGroup = std::make_shared<Ui::RadioenumGroup<Mode>>(
		_manager->active() ? Mode::Vless : Mode::Official);
	_officialRadio = inner->add(
		object_ptr<Ui::Radioenum<Mode>>(
			inner,
			_modeGroup,
			Mode::Official,
			tr::lng_vless_official(tr::now)),
		st::proxyUsePadding);
	_vlessRadio = inner->add(
		object_ptr<Ui::Radioenum<Mode>>(
			inner,
			_modeGroup,
			Mode::Vless,
			tr::lng_vless_proxy(tr::now)),
		st::proxyUsePadding);
	_modeGroup->setChangedCallback([=](Mode mode) {
		modeChanged(mode);
	});

	_status = inner->add(
		object_ptr<Ui::FlatLabel>(
			inner,
			QString(),
			st::boxDividerLabel),
		st::proxyAboutPadding);

	_importLink = Settings::AddButtonWithIcon(
		inner,
		tr::lng_vless_import_link(),
		st::settingsButton,
		{ &st::menuIconLink }).get();
	_importLink->setClickedCallback([=] {
		showImportLinkBox();
	});

	_subscription = inner->add(
		object_ptr<Ui::VerticalLayout>(inner));
	_nodes = inner->add(
		object_ptr<Ui::VerticalLayout>(inner));
	inner->add(
		object_ptr<Ui::FlatLabel>(
			inner,
			tr::lng_vless_node_hint(tr::now),
			st::boxDividerLabel),
		st::proxyAboutPadding);

	inner->resizeToWidth(st::boxWideWidth);
	setInnerWidget(std::move(wrap));
	refresh();

	_manager->changes(
	) | rpl::on_next([=] {
		scheduleRefresh();
	}, _lifetime);
}

void VlessProxyBox::scheduleRefresh() {
	if (_refreshScheduled) {
		return;
	}
	_refreshScheduled = true;
	InvokeQueued(this, [=] {
		_refreshScheduled = false;
		refresh();
	});
}

void VlessProxyBox::refresh() {
	if (!_manager) {
		return;
	}
	_changingMode = true;
	_modeGroup->setValue(
		_manager->active() ? Mode::Vless : Mode::Official);
	_changingMode = false;

	const auto busy = _manager->busy();
	_officialRadio->setEnabled(!busy);
	_vlessRadio->setEnabled(!busy);
	if (_importLink) {
		_importLink->setEnabled(!busy);
	}
	refreshStatus();
	refreshSubscription();
	refreshNodes();

	if (_inner) {
		_inner->resizeToWidth(st::boxWideWidth);
	}
}

void VlessProxyBox::refreshStatus() {
	if (!_status || !_manager) {
		return;
	}
	auto status = QString();
	if (_manager->busy()) {
		status = tr::lng_vless_updating_subscription(tr::now);
	} else if (!_manager->error().isEmpty()) {
		status = _manager->error();
	} else if (_manager->active()) {
		const auto &data = _manager->data();
		if (const auto node = data.findNode(data.activeNodeId)) {
			status = tr::lng_vless_connected(
				tr::now,
				lt_name,
				node->name);
		} else {
			status = tr::lng_vless_not_connected(tr::now);
		}
	} else {
		status = tr::lng_vless_not_connected(tr::now);
	}
	_status->setText(status);
}

void VlessProxyBox::refreshSubscription() {
	if (!_subscription || !_manager) {
		return;
	}
	_subscription->clear();

	const auto busy = _manager->busy();
	const auto url = _manager->data().subscriptionUrl;
	if (url.isEmpty()) {
		const auto button = Settings::AddButtonWithIcon(
			_subscription,
			tr::lng_vless_import_subscription(),
			st::settingsButton,
			{ &st::menuIconLink });
		button->setEnabled(!busy);
		button->setClickedCallback([=] {
			showImportSubscriptionBox();
		});
	} else {
		_subscription->add(
			object_ptr<Ui::FlatLabel>(
				_subscription,
				tr::lng_vless_subscription(tr::now) + u": "_q + url,
				st::boxDividerLabel),
			st::proxyAboutPadding);
		const auto update = Settings::AddButtonWithIcon(
			_subscription,
			tr::lng_vless_update_subscription(),
			st::settingsButton,
			{ &st::menuIconRestore });
		update->setEnabled(!busy);
		update->setClickedCallback([=] {
			_manager->updateSubscription();
			scheduleRefresh();
		});
		const auto remove = Settings::AddButtonWithIcon(
			_subscription,
			tr::lng_vless_remove_subscription(),
			st::settingsButton,
			{ &st::menuIconDelete });
		remove->setEnabled(!busy);
		remove->setClickedCallback([=] {
			confirmRemoveSubscription();
		});
	}
	_subscription->resizeToWidth(st::boxWideWidth);
}

void VlessProxyBox::refreshNodes() {
	if (!_nodes || !_manager) {
		return;
	}
	_nodes->clear();
	const auto busy = _manager->busy();
	const auto &data = _manager->data();
	if (data.nodes.empty()) {
		_nodes->add(
			object_ptr<Ui::FlatLabel>(
				_nodes,
				tr::lng_vless_no_nodes(tr::now),
				st::boxDividerLabel),
			st::proxyAboutPadding);
	} else {
		for (const auto &node : data.nodes) {
			const auto active = _manager->active()
				&& (data.activeNodeId == node.id);
			const auto id = node.id;
			const auto nodeName = node.name;
			auto button = object_ptr<VlessNodeButton>(
				_nodes,
				NodeButtonText(node, active),
				[=] { showRenameBox(id, nodeName); },
				[=] {
					_manager->removeNode(id);
					scheduleRefresh();
				});
			button->setClickedCallback([=] {
				_manager->activateNode(id);
				scheduleRefresh();
			});
			button->setEnabled(!busy);
			_nodes->add(std::move(button));
		}
	}
	_nodes->resizeToWidth(st::boxWideWidth);
}

void VlessProxyBox::modeChanged(Mode mode) {
	if (_changingMode || !_manager) {
		return;
	}
	if (_manager->busy()) {
		_changingMode = true;
		_modeGroup->setValue(
			_manager->active() ? Mode::Vless : Mode::Official);
		_changingMode = false;
		return;
	}
	if (mode == Mode::Official) {
		if (_manager->active()) {
			const auto &settings = Core::App().settings().proxy();
			Core::App().setCurrentProxy(
				settings.selected(),
				settings.settings());
		}
	} else if (!_manager->active() && !_manager->activateLast()) {
		_changingMode = true;
		_modeGroup->setValue(Mode::Official);
		_changingMode = false;
	}
	scheduleRefresh();
}

void VlessProxyBox::showRenameBox(
		const QString &id,
		const QString &name) {
	if (!_manager || _manager->busy()) {
		return;
	}
	uiShow()->showBox(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::lng_vless_rename_title());
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::SingleLine,
				tr::lng_vless_rename_placeholder(),
				name));
		field->setMaxLength(128);
		field->selectAll();
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(tr::lng_settings_save(), [=] {
			const auto manager = Core::App().vlessProxy();
			if (manager && manager->renameNode(id, field->getLastText())) {
				box->closeBox();
			} else {
				field->showError();
			}
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void VlessProxyBox::showImportLinkBox() {
	if (!_manager || _manager->busy()) {
		return;
	}
	uiShow()->showBox(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::lng_vless_import_link());
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::MultiLine,
				tr::lng_vless_link_placeholder(),
				QString()));
		field->setMaxLength(65536);
		field->setInputMethodHints(
			Qt::ImhUrlCharactersOnly
			| Qt::ImhNoAutoUppercase
			| Qt::ImhNoPredictiveText);
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(tr::lng_vless_import(), [=] {
			const auto manager = Core::App().vlessProxy();
			if (manager && manager->addManualLinks(field->getLastText())) {
				box->closeBox();
			} else {
				field->showError();
			}
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void VlessProxyBox::showImportSubscriptionBox() {
	if (!_manager || _manager->busy()) {
		return;
	}
	uiShow()->showBox(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(tr::lng_vless_import_subscription());
		const auto field = box->addRow(
			object_ptr<Ui::InputField>(
				box,
				st::defaultInputField,
				Ui::InputField::Mode::NoNewlines,
				tr::lng_vless_subscription_placeholder(),
				QString()));
		field->setMaxLength(2048);
		field->setInputMethodHints(
			Qt::ImhUrlCharactersOnly
			| Qt::ImhNoAutoUppercase
			| Qt::ImhNoPredictiveText);
		box->setFocusCallback([=] {
			field->setFocusFast();
		});
		box->addButton(tr::lng_vless_import(), [=] {
			const auto manager = Core::App().vlessProxy();
			if (manager
				&& manager->importSubscription(field->getLastText())) {
				box->closeBox();
			} else {
				field->showError();
			}
		});
		box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
	}));
}

void VlessProxyBox::confirmRemoveSubscription() {
	if (!_manager || _manager->busy()) {
		return;
	}
	uiShow()->showBox(Ui::MakeConfirmBox({
		.text = tr::lng_vless_remove_subscription_confirm(),
		.confirmed = [=](Fn<void()> close) {
			close();
			if (const auto manager = Core::App().vlessProxy()) {
				manager->removeSubscription();
			}
		},
		.confirmText = tr::lng_vless_remove_subscription(),
		.cancelText = tr::lng_cancel(),
	}));
}
