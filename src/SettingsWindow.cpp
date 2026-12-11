// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include "SettingsWindow.hpp"
#include "AdaptiveCloudManager.hpp"
#include "LiquidGlassStyle.hpp"
#include "McpServer.hpp"
#include "TranslationManager.hpp"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QEasingCurve>
#include <QFileDialog>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

namespace PandaManager {

// ─────────────────────────────────────────────────────────────────────────────
// AddCloudServiceDialog
// ─────────────────────────────────────────────────────────────────────────────

AddCloudServiceDialog::AddCloudServiceDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(trKey("cloud.add_title"));
    setMinimumWidth(500);

    const auto& lg = LiquidGlassManager::instance();
    setStyleSheet(lg.buildStyleSheet(lg.isDarkEffective(), lg.isEnabled()));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);

    auto* title = new QLabel(QStringLiteral("<b>%1</b>").arg(trKey("cloud.add_title")), this);
    title->setObjectName(QStringLiteral("SettingsCardTitle"));
    root->addWidget(title);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(0, 1);

    auto* provLbl = new QLabel(trKey("cloud.provider"), this);
    auto* provCombo = new QComboBox(this);
    provCombo->setMinimumWidth(230);
    for (const QString& id : CloudServiceRegistry::supportedProviders()) {
        provCombo->addItem(CloudServiceRegistry::providerDisplayName(id), id);
    }

    auto* nameLbl = new QLabel(trKey("cloud.name"), this);
    auto* nameEdit = new QLineEdit(this);
    nameEdit->setMinimumWidth(230);
    nameEdit->setText(CloudServiceRegistry::providerDisplayName(provCombo->currentData().toString()));

    auto* pathLbl = new QLabel(trKey("cloud.mount_path"), this);
    auto* pathRow = new QHBoxLayout();
    auto* pathEdit = new QLineEdit(this);
    const QString cloudBase = QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                              + QStringLiteral("/Cloud/");
    pathEdit->setText(cloudBase + QStringLiteral("WebDAV"));

    auto* browseBtn = new QPushButton(QStringLiteral("…"), this);
    browseBtn->setMaximumWidth(40);
    pathRow->addWidget(pathEdit, 1);
    pathRow->addWidget(browseBtn);

    auto* endpointLbl = new QLabel(trKey("cloud.endpoint"), this);
    auto* endpointEdit = new QLineEdit(this);
    endpointEdit->setPlaceholderText(QStringLiteral("https://cloud.example.com/remote.php/dav/..."));

    auto* tokenLbl = new QLabel(trKey("cloud.token"), this);
    auto* tokenEdit = new QLineEdit(this);
    tokenEdit->setEchoMode(QLineEdit::Password);
    tokenEdit->setPlaceholderText(QStringLiteral("Optional Bearer / App Token"));

    connect(provCombo, &QComboBox::currentIndexChanged, this, [provCombo, nameEdit, pathEdit, cloudBase] {
        const QString pid = provCombo->currentData().toString();
        const QString disp = CloudServiceRegistry::providerDisplayName(pid);
        nameEdit->setText(disp);
        QString folder = disp;
        folder.remove(QLatin1Char(' ')).remove(QLatin1Char('/'));
        pathEdit->setText(cloudBase + folder);
    });
    connect(browseBtn, &QPushButton::clicked, this, [this, pathEdit] {
        const QString dir = QFileDialog::getExistingDirectory(this, trKey("cloud.mount_path"), pathEdit->text());
        if (!dir.isEmpty()) {
            pathEdit->setText(dir);
        }
    });

    grid->addWidget(provLbl, 0, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(provCombo, 0, 1, Qt::AlignRight | Qt::AlignVCenter);
    grid->addWidget(nameLbl, 1, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(nameEdit, 1, 1, Qt::AlignRight | Qt::AlignVCenter);
    grid->addWidget(pathLbl, 2, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addLayout(pathRow, 2, 1);
    grid->addWidget(endpointLbl, 3, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(endpointEdit, 3, 1);
    grid->addWidget(tokenLbl, 4, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(tokenEdit, 4, 1);
    root->addLayout(grid);

    auto* hint = new QLabel(trKey("cloud.hint"), this);
    hint->setObjectName(QStringLiteral("MutedLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* btns = new QHBoxLayout();
    btns->addStretch(1);
    auto* cancelBtn = new QPushButton(trKey("ql.close"), this);
    auto* addBtn = new QPushButton(trKey("cloud.confirm_add"), this);
    addBtn->setObjectName(QStringLiteral("PrimaryButton"));
    btns->addWidget(cancelBtn);
    btns->addWidget(addBtn);
    root->addLayout(btns);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(addBtn, &QPushButton::clicked, this, [this, provCombo, nameEdit, pathEdit, endpointEdit, tokenEdit] {
        const QString label = nameEdit->text().trimmed();
        const QString path = QDir::cleanPath(pathEdit->text().trimmed());
        if (label.isEmpty() || path.isEmpty()) {
            return;
        }
        CloudServiceEntry entry;
        entry.provider = provCombo->currentData().toString();
        entry.label = label;
        entry.mountPath = path;
        entry.endpoint = endpointEdit->text().trimmed();
        entry.token = tokenEdit->text().trimmed();
        CloudServiceRegistry::instance().addService(entry);
        accept();
    });
}

void AddCloudServiceDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    LiquidGlassManager::instance().applyToWindow(this, LiquidGlassManager::instance().isEnabled());
}

void AddCloudServiceDialog::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    LiquidGlassManager::instance().paintGlassBackdrop(
        p, rect(),
        LiquidGlassManager::instance().isDarkEffective(),
        LiquidGlassManager::instance().isEnabled(),
        12);
}

// ─────────────────────────────────────────────────────────────────────────────
// SettingsWindow — strictly Text Left, Controls/Buttons Right on every row
// ─────────────────────────────────────────────────────────────────────────────

SettingsWindow::SettingsWindow(McpServer* mcpServer, QWidget* parent)
    : QDialog(parent)
    , m_mcpServer(mcpServer)
{
    setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint | Qt::WindowMaximizeButtonHint);
    setMinimumSize(900, 620);
    resize(960, 660);
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_winAnim = new QPropertyAnimation(this, "windowOpacity", this);
    m_winAnim->setEasingCurve(QEasingCurve::OutQuart);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(14);

    // Left navigation rail
    auto* navCard = new QFrame(this);
    navCard->setObjectName(QStringLiteral("DolphinSectionCard"));
    navCard->setFixedWidth(252);
    auto* navLay = new QVBoxLayout(navCard);
    navLay->setContentsMargins(6, 10, 6, 10);
    navLay->setSpacing(4);

    m_navList = new QListWidget(navCard);
    m_navList->setObjectName(QStringLiteral("SettingsNavList"));
    m_navList->setFrameShape(QFrame::NoFrame);
    m_navList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_navList->setMouseTracking(true);
    m_navList->setItemDelegate(new FluentSidebarDelegate(m_navList));

    auto addNav = [this](const char* key, const char* icon) {
        auto* item = new QListWidgetItem(m_navList);
        item->setData(Qt::UserRole + 1, QString::fromUtf8(key));
        item->setData(Qt::UserRole + 2, QString::fromUtf8(icon));
    };
    addNav("settings.section.appearance", "palette");
    addNav("settings.section.explorer",   "folder");
    addNav("settings.section.shortcuts",  "keyboard");
    addNav("settings.section.cloud",      "cloud");
    addNav("settings.section.mcp",        "server");
    addNav("settings.section.language",   "globe");
    addNav("settings.section.about",      "info");
    m_navList->setCurrentRow(0);
    navLay->addWidget(m_navList, 1);
    root->addWidget(navCard);

    // Right elevated content card
    auto* contentCard = new QFrame(this);
    contentCard->setObjectName(QStringLiteral("DolphinSectionCard"));
    auto* contentLay = new QVBoxLayout(contentCard);
    contentLay->setContentsMargins(24, 22, 24, 20);
    contentLay->setSpacing(12);

    m_pages = new QStackedWidget(contentCard);
    m_pages->addWidget(buildAppearancePage()); // 0
    m_pages->addWidget(buildExplorerPage());   // 1
    m_pages->addWidget(buildShortcutsPage());  // 2
    m_pages->addWidget(buildCloudPage());      // 3
    m_pages->addWidget(buildMcpPage());        // 4
    m_pages->addWidget(buildLanguagePage());   // 5
    m_pages->addWidget(buildAboutPage());      // 6

    m_pageEffect = new QGraphicsOpacityEffect(m_pages);
    m_pageEffect->setOpacity(1.0);
    m_pageEffect->setEnabled(false);
    m_pages->setGraphicsEffect(m_pageEffect);

    m_pageAnim = new QPropertyAnimation(m_pageEffect, "opacity", this);
    m_pageAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_pageAnim, &QPropertyAnimation::finished, this, [this] {
        m_pageEffect->setEnabled(false);
    });

    contentLay->addWidget(m_pages, 1);
    root->addWidget(contentCard, 1);

    connect(m_navList, &QListWidget::currentRowChanged, this, &SettingsWindow::switchPage);

    syncFromManagers();
    retranslateUi();
    applyTheme();
}

void SettingsWindow::openSection(int index)
{
    if (index >= 0 && index < m_navList->count()) {
        m_navList->setCurrentRow(index);
    }
    showWithAnimation();
}

void SettingsWindow::showWithAnimation()
{
    syncFromManagers();
    const int dur = LiquidGlassManager::instance().effectiveAnimDuration(170);
    m_winAnim->stop();
    if (dur <= 0) {
        setWindowOpacity(1.0);
        show();
        raise();
        activateWindow();
        return;
    }
    setWindowOpacity(0.0);
    show();
    raise();
    activateWindow();
    m_winAnim->setDuration(dur);
    m_winAnim->setStartValue(0.0);
    m_winAnim->setEndValue(1.0);
    m_winAnim->start();
}

void SettingsWindow::switchPage(int idx)
{
    if (idx < 0 || idx >= m_pages->count()) return;
    m_pages->setCurrentIndex(idx);

    const int dur = LiquidGlassManager::instance().effectiveAnimDuration(140);
    if (dur <= 0) return;
    m_pageAnim->stop();
    m_pageEffect->setEnabled(true);
    m_pageAnim->setDuration(dur);
    m_pageAnim->setStartValue(0.45);
    m_pageAnim->setEndValue(1.0);
    m_pageAnim->start();
}

QWidget* SettingsWindow::buildAppearancePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(16);

    m_appearanceTitle = new QLabel(page);
    m_appearanceTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_appearanceTitle);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(16);
    grid->setColumnStretch(0, 1);

    // Row 0: Theme
    m_themeLabel = new QLabel(page);
    m_themeCombo = new QComboBox(page);
    m_themeCombo->addItems({QString(), QString(), QString()});
    connect(m_themeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing) return;
        LiquidGlassManager::instance().setThemeMode(static_cast<LiquidGlassManager::ThemeMode>(idx));
    });
    grid->addWidget(m_themeLabel, 0, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_themeCombo, 0, 1, Qt::AlignRight | Qt::AlignVCenter);

    // Row 1: Liquid Glass
    m_glassLabel = new QLabel(page);
    m_glassSwitch = new FluentToggleSwitch(page);
    connect(m_glassSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        m_opacitySlider->setEnabled(on);
        if (m_syncing) return;
        LiquidGlassManager::instance().setEnabled(on);
    });
    grid->addWidget(m_glassLabel, 1, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_glassSwitch, 1, 1, Qt::AlignRight | Qt::AlignVCenter);

    // Row 2: Opacity
    m_opacityLabel = new QLabel(page);
    auto* opBox = new QHBoxLayout();
    m_opacitySlider = new QSlider(Qt::Horizontal, page);
    m_opacitySlider->setRange(55, 95);
    m_opacitySlider->setMinimumWidth(180);
    m_opacityValue = new QLabel(page);
    m_opacityValue->setMinimumWidth(42);
    m_opacityValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    connect(m_opacitySlider, &QSlider::valueChanged, this, [this](int v) {
        m_opacityValue->setText(QStringLiteral("%1%").arg(v));
        if (m_syncing) return;
        LiquidGlassManager::instance().setGlassOpacity(v);
    });
    opBox->addWidget(m_opacitySlider);
    opBox->addWidget(m_opacityValue);
    grid->addWidget(m_opacityLabel, 2, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addLayout(opBox, 2, 1, Qt::AlignRight | Qt::AlignVCenter);

    // Row 3: Accent swatches
    m_accentLabel = new QLabel(page);
    auto* swatchRow = new QHBoxLayout();
    swatchRow->setSpacing(10);
    for (const auto& preset : LiquidGlassManager::accentPresets()) {
        auto* btn = new QToolButton(page);
        btn->setFixedSize(28, 28);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setProperty("accentId", preset.id);
        const QString id = preset.id;
        connect(btn, &QToolButton::clicked, this, [this, id] {
            LiquidGlassManager::instance().setAccentPreset(id);
            updateAccentSwatches();
        });
        m_accentButtons.append(btn);
        swatchRow->addWidget(btn);
    }
    grid->addWidget(m_accentLabel, 3, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addLayout(swatchRow, 3, 1, Qt::AlignRight | Qt::AlignVCenter);

    // Row 4: Animations
    m_animLabel = new QLabel(page);
    m_animSwitch = new FluentToggleSwitch(page);
    connect(m_animSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        m_animSpeedCombo->setEnabled(on);
        if (m_syncing) return;
        LiquidGlassManager::instance().setAnimationsEnabled(on);
    });
    grid->addWidget(m_animLabel, 4, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_animSwitch, 4, 1, Qt::AlignRight | Qt::AlignVCenter);

    // Row 5: Speed
    m_animSpeedLabel = new QLabel(page);
    m_animSpeedCombo = new QComboBox(page);
    m_animSpeedCombo->addItems({QString(), QString(), QString()});
    connect(m_animSpeedCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing) return;
        const int ms = (idx == 0) ? 120 : (idx == 2 ? 280 : 200);
        LiquidGlassManager::instance().setAnimationDurationMs(ms);
    });
    grid->addWidget(m_animSpeedLabel, 5, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_animSpeedCombo, 5, 1, Qt::AlignRight | Qt::AlignVCenter);

    lay->addLayout(grid);
    lay->addStretch(1);
    return page;
}

QWidget* SettingsWindow::buildExplorerPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(16);

    m_explorerTitle = new QLabel(page);
    m_explorerTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_explorerTitle);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(16);
    grid->setColumnStretch(0, 1);

    m_viewLabel = new QLabel(page);
    m_viewCombo = new QComboBox(page);
    m_viewCombo->addItems({QString(), QString()});
    connect(m_viewCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing) return;
        emit viewModeChangedFromSettings(idx == 1);
    });
    grid->addWidget(m_viewLabel, 0, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_viewCombo, 0, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_densityLabel = new QLabel(page);
    m_densityCombo = new QComboBox(page);
    m_densityCombo->addItems({QString(), QString(), QString()});
    connect(m_densityCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing) return;
        const int px = (idx == 0) ? 28 : (idx == 2 ? 42 : 34);
        LiquidGlassManager::instance().setRowDensity(px);
    });
    grid->addWidget(m_densityLabel, 1, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_densityCombo, 1, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_iconSizeLabel = new QLabel(page);
    m_iconSizeCombo = new QComboBox(page);
    m_iconSizeCombo->addItems({QStringLiteral("36 px"), QStringLiteral("48 px"), QStringLiteral("64 px")});
    connect(m_iconSizeCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing) return;
        const int sz = (idx == 0) ? 36 : (idx == 2 ? 64 : 48);
        LiquidGlassManager::instance().setIconSize(sz);
    });
    grid->addWidget(m_iconSizeLabel, 2, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_iconSizeCombo, 2, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_hiddenLabel = new QLabel(page);
    m_hiddenSwitch = new FluentToggleSwitch(page);
    connect(m_hiddenSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        emit hiddenFilesChangedFromSettings(on);
    });
    grid->addWidget(m_hiddenLabel, 3, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_hiddenSwitch, 3, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_confirmDeleteLabel = new QLabel(page);
    m_confirmDeleteSwitch = new FluentToggleSwitch(page);
    connect(m_confirmDeleteSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        LiquidGlassManager::instance().setConfirmDelete(on);
    });
    grid->addWidget(m_confirmDeleteLabel, 4, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_confirmDeleteSwitch, 4, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_startSplitLabel = new QLabel(page);
    m_startSplitSwitch = new FluentToggleSwitch(page);
    connect(m_startSplitSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        LiquidGlassManager::instance().setStartSplit(on);
    });
    grid->addWidget(m_startSplitLabel, 5, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_startSplitSwitch, 5, 1, Qt::AlignRight | Qt::AlignVCenter);

    lay->addLayout(grid);
    lay->addStretch(1);
    return page;
}

QWidget* SettingsWindow::buildShortcutsPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);

    auto* topRow = new QHBoxLayout();
    m_shortcutsTitle = new QLabel(page);
    m_shortcutsTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    m_btnResetSc = new QPushButton(page);
    m_btnResetSc->setCursor(Qt::PointingHandCursor);
    connect(m_btnResetSc, &QPushButton::clicked, this, [this] {
        ShortcutManager::instance().resetDefaults();
        syncFromManagers();
    });
    topRow->addWidget(m_shortcutsTitle, 1, Qt::AlignLeft | Qt::AlignVCenter);
    topRow->addWidget(m_btnResetSc, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(topRow);

    auto* scroll = new QScrollArea(page);
    scroll->setObjectName(QStringLiteral("SettingsScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* host = new QWidget(scroll);
    host->setObjectName(QStringLiteral("SettingsScrollContent"));
    auto* grid = new QGridLayout(host);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(0, 1);

    int row = 0;
    for (const auto& entry : ShortcutManager::entries()) {
        auto* lbl = new QLabel(host);
        auto* edit = new QKeySequenceEdit(host);
        edit->setMaximumWidth(170);
        const QString id = entry.id;
        connect(edit, &QKeySequenceEdit::keySequenceChanged, this, [this, id](const QKeySequence& seq) {
            if (m_syncing) return;
            ShortcutManager::instance().setSequence(id, seq);
        });
        m_scLabels.insert(id, lbl);
        m_scEdits.insert(id, edit);
        grid->addWidget(lbl, row, 0, Qt::AlignLeft | Qt::AlignVCenter);
        grid->addWidget(edit, row, 1, Qt::AlignRight | Qt::AlignVCenter);
        ++row;
    }

    scroll->setWidget(host);
    lay->addWidget(scroll, 1);
    return page;
}

QWidget* SettingsWindow::buildCloudPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);

    m_cloudTitle = new QLabel(page);
    m_cloudTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_cloudTitle);

    // Row: Adaptive timeout switch (Text Left, Switch Right)
    auto* adaptRow = new QHBoxLayout();
    auto* adaptTextCol = new QVBoxLayout();
    adaptTextCol->setSpacing(2);
    m_cloudAdaptiveLabel = new QLabel(page);
    m_cloudAdaptiveSub = new QLabel(page);
    m_cloudAdaptiveSub->setObjectName(QStringLiteral("MutedLabel"));
    m_cloudAdaptiveSub->setWordWrap(true);
    adaptTextCol->addWidget(m_cloudAdaptiveLabel);
    adaptTextCol->addWidget(m_cloudAdaptiveSub);

    m_cloudAdaptiveSw = new FluentToggleSwitch(page);
    connect(m_cloudAdaptiveSw, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        AdaptiveCloudManager::instance().setAdaptiveTimeoutEnabled(on);
        refreshCloudList();
    });
    adaptRow->addLayout(adaptTextCol, 1);
    adaptRow->addWidget(m_cloudAdaptiveSw, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(adaptRow);

    m_cloudList = new QListWidget(page);
    m_cloudList->setFrameShape(QFrame::NoFrame);
    lay->addWidget(m_cloudList, 1);

    // Action row: Text Left, Buttons Right
    auto* btnRow = new QHBoxLayout();
    m_cloudActionLabel = new QLabel(page);
    m_cloudActionLabel->setObjectName(QStringLiteral("MutedLabel"));
    m_btnToggleCloud = new QPushButton(page);
    m_btnToggleCloud->setCursor(Qt::PointingHandCursor);
    m_btnAddCloud = new QPushButton(page);
    m_btnAddCloud->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnAddCloud->setCursor(Qt::PointingHandCursor);
    m_btnDelCloud = new QPushButton(page);
    m_btnDelCloud->setCursor(Qt::PointingHandCursor);

    connect(m_btnToggleCloud, &QPushButton::clicked, this, [this] {
        auto* item = m_cloudList->currentItem();
        if (!item) return;
        const QString id = item->data(Qt::UserRole).toString();
        auto& acm = AdaptiveCloudManager::instance();
        if (acm.isServiceOnline(id)) {
            acm.sleepService(id);
        } else {
            for (const auto& s : CloudServiceRegistry::instance().services()) {
                if (s.id == id) {
                    acm.wakeService(s.id, s.endpoint, s.token);
                    break;
                }
            }
        }
    });
    connect(m_btnAddCloud, &QPushButton::clicked, this, [this] {
        AddCloudServiceDialog dlg(this);
        dlg.exec();
    });
    connect(m_btnDelCloud, &QPushButton::clicked, this, [this] {
        auto* item = m_cloudList->currentItem();
        if (!item) return;
        const QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty()) {
            AdaptiveCloudManager::instance().sleepService(id);
            CloudServiceRegistry::instance().removeService(id);
        }
    });
    connect(&CloudServiceRegistry::instance(), &CloudServiceRegistry::servicesChanged,
            this, &SettingsWindow::refreshCloudList);
    connect(&AdaptiveCloudManager::instance(), &AdaptiveCloudManager::serviceStateChanged,
            this, [this](const QString&, bool, int) { refreshCloudList(); });

    btnRow->addWidget(m_cloudActionLabel, 1, Qt::AlignLeft | Qt::AlignVCenter);
    btnRow->addWidget(m_btnToggleCloud, 0, Qt::AlignRight | Qt::AlignVCenter);
    btnRow->addWidget(m_btnDelCloud, 0, Qt::AlignRight | Qt::AlignVCenter);
    btnRow->addWidget(m_btnAddCloud, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(btnRow);

    refreshCloudList();
    return page;
}

QWidget* SettingsWindow::buildMcpPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);

    m_mcpTitle = new QLabel(page);
    m_mcpTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_mcpTitle);

    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(14);
    grid->setColumnStretch(0, 1);

    m_mcpTcpLabel = new QLabel(page);
    m_mcpTcpSwitch = new FluentToggleSwitch(page);
    connect(m_mcpTcpSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        LiquidGlassManager::instance().setMcpTcpEnabled(on);
    });
    grid->addWidget(m_mcpTcpLabel, 0, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_mcpTcpSwitch, 0, 1, Qt::AlignRight | Qt::AlignVCenter);

    m_mcpRoLabel = new QLabel(page);
    m_mcpRoSwitch = new FluentToggleSwitch(page);
    connect(m_mcpRoSwitch, &QAbstractButton::toggled, this, [this](bool on) {
        if (m_syncing) return;
        LiquidGlassManager::instance().setMcpReadOnly(on);
    });
    grid->addWidget(m_mcpRoLabel, 1, 0, Qt::AlignLeft | Qt::AlignVCenter);
    grid->addWidget(m_mcpRoSwitch, 1, 1, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(grid);

    m_mcpConfigEdit = new QPlainTextEdit(page);
    m_mcpConfigEdit->setReadOnly(true);
    m_mcpConfigEdit->setFont(QFont(QStringLiteral("Monospace"), 10));
    m_mcpConfigEdit->setMaximumHeight(190);
    m_mcpConfigEdit->setPlainText(
        McpServer::sampleClientConfigJson(QCoreApplication::applicationFilePath()));
    lay->addWidget(m_mcpConfigEdit);

    // Status text Left, Copy button Right
    auto* row = new QHBoxLayout();
    m_mcpStatusLbl = new QLabel(page);
    m_mcpStatusLbl->setObjectName(QStringLiteral("MutedLabel"));
    m_btnCopyMcp = new QPushButton(page);
    m_btnCopyMcp->setObjectName(QStringLiteral("PrimaryButton"));
    m_btnCopyMcp->setCursor(Qt::PointingHandCursor);
    connect(m_btnCopyMcp, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_mcpConfigEdit->toPlainText());
    });
    row->addWidget(m_mcpStatusLbl, 1, Qt::AlignLeft | Qt::AlignVCenter);
    row->addWidget(m_btnCopyMcp, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(row);
    lay->addStretch(1);

    if (m_mcpServer) {
        connect(m_mcpServer, &McpServer::statusChanged, this, &SettingsWindow::refreshMcpStatus);
    }
    return page;
}

QWidget* SettingsWindow::buildLanguagePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(16);

    m_languageTitle = new QLabel(page);
    m_languageTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_languageTitle);

    auto* row = new QHBoxLayout();
    m_languageLabel = new QLabel(page);
    m_langCombo = new QComboBox(page);
    m_langCombo->addItem(QString(), QStringLiteral("auto"));
    for (const auto& info : TranslationManager::supportedLanguages()) {
        m_langCombo->addItem(info.nativeName, info.code);
    }
    connect(m_langCombo, &QComboBox::currentIndexChanged, this, [this](int idx) {
        if (m_syncing || idx < 0) return;
        TranslationManager::instance().setLanguage(m_langCombo->itemData(idx).toString());
    });
    row->addWidget(m_languageLabel, 1, Qt::AlignLeft | Qt::AlignVCenter);
    row->addWidget(m_langCombo, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(row);
    lay->addStretch(1);
    return page;
}

QWidget* SettingsWindow::buildAboutPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(18);

    m_aboutTitle = new QLabel(page);
    m_aboutTitle->setObjectName(QStringLiteral("SettingsHeaderTitle"));
    lay->addWidget(m_aboutTitle);

    auto* top = new QHBoxLayout();
    top->setSpacing(16);
    auto* logo = new QLabel(page);
    logo->setFixedSize(56, 56);
    logo->setPixmap(QPixmap(QStringLiteral(":/icons/panda_icon.png"))
                        .scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    auto* infoCol = new QVBoxLayout();
    infoCol->setSpacing(4);
    auto* nameLbl = new QLabel(QStringLiteral("<b style='font-size:15px;'>PandaManager v1.0.0</b>"), page);
    m_aboutSummary = new QLabel(page);
    m_aboutSummary->setObjectName(QStringLiteral("MutedLabel"));
    m_aboutSummary->setWordWrap(true);
    infoCol->addWidget(nameLbl);
    infoCol->addWidget(m_aboutSummary);

    top->addWidget(logo);
    top->addLayout(infoCol, 1);
    lay->addLayout(top);

    // Text/Link label Left, Buttons Right
    auto* btns = new QHBoxLayout();
    btns->setSpacing(10);
    auto* linksLbl = new QLabel(QStringLiteral("github.com/d4ruerk/PandaManager  •  ko-fi.com/d4ruerk"), page);
    linksLbl->setObjectName(QStringLiteral("MutedLabel"));
    m_githubBtn = new QPushButton(page);
    m_githubBtn->setCursor(Qt::PointingHandCursor);
    connect(m_githubBtn, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://github.com/d4ruerk/PandaManager")));
    });
    m_kofiBtn = new QPushButton(page);
    m_kofiBtn->setObjectName(QStringLiteral("PrimaryButton"));
    m_kofiBtn->setCursor(Qt::PointingHandCursor);
    connect(m_kofiBtn, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://ko-fi.com/d4ruerk")));
    });
    btns->addWidget(linksLbl, 1, Qt::AlignLeft | Qt::AlignVCenter);
    btns->addWidget(m_githubBtn, 0, Qt::AlignRight | Qt::AlignVCenter);
    btns->addWidget(m_kofiBtn, 0, Qt::AlignRight | Qt::AlignVCenter);
    lay->addLayout(btns);
    lay->addStretch(1);
    return page;
}

void SettingsWindow::refreshCloudList()
{
    m_cloudList->clear();
    const auto& acm = AdaptiveCloudManager::instance();
    for (const auto& svc : CloudServiceRegistry::instance().services()) {
        const bool online = acm.isServiceOnline(svc.id);
        const int timeoutMins = acm.effectiveTimeoutMinutes(svc.id);
        const qint64 remDays = (acm.learningRemainingSeconds(svc.id) + 86399) / 86400;
        const QString stateStr = online
            ? trKey("cloud.state_online").arg(timeoutMins)
            : trKey("cloud.state_dormant");
        const QString learnStr = (remDays > 0)
            ? trKey("cloud.learning_days").arg(remDays)
            : trKey("cloud.adaptive_active").arg(timeoutMins);

        const QString txt = QStringLiteral("%1 (%2)  •  %3  •  %4")
            .arg(svc.label,
                 CloudServiceRegistry::providerDisplayName(svc.provider),
                 stateStr,
                 learnStr);
        auto* item = new QListWidgetItem(txt, m_cloudList);
        item->setData(Qt::UserRole, svc.id);
        item->setToolTip(svc.mountPath);
    }
}

void SettingsWindow::refreshMcpStatus()
{
    const bool listening = m_mcpServer && m_mcpServer->isListening();
    m_mcpStatusLbl->setText(listening
        ? trKey("mcp.status_on").arg(m_mcpServer->port())
        : trKey("mcp.status_off"));
}

void SettingsWindow::syncFromManagers()
{
    m_syncing = true;
    const auto& lg = LiquidGlassManager::instance();

    m_themeCombo->setCurrentIndex(static_cast<int>(lg.themeMode()));
    m_glassSwitch->setChecked(lg.isEnabled());
    m_opacitySlider->setValue(lg.glassOpacity());
    m_opacitySlider->setEnabled(lg.isEnabled());
    m_opacityValue->setText(QStringLiteral("%1%").arg(lg.glassOpacity()));

    m_animSwitch->setChecked(lg.animationsEnabled());
    m_animSpeedCombo->setEnabled(lg.animationsEnabled());
    const int dur = lg.animationDurationMs();
    m_animSpeedCombo->setCurrentIndex(dur <= 140 ? 0 : (dur >= 250 ? 2 : 1));

    const int dens = lg.rowDensity();
    m_densityCombo->setCurrentIndex(dens <= 30 ? 0 : (dens >= 39 ? 2 : 1));

    const int ico = lg.iconSize();
    m_iconSizeCombo->setCurrentIndex(ico <= 40 ? 0 : (ico >= 58 ? 2 : 1));

    m_confirmDeleteSwitch->setChecked(lg.confirmDelete());
    m_startSplitSwitch->setChecked(lg.startSplit());
    m_cloudAdaptiveSw->setChecked(AdaptiveCloudManager::instance().adaptiveTimeoutEnabled());

    m_mcpTcpSwitch->setChecked(lg.mcpTcpEnabled());
    m_mcpRoSwitch->setChecked(lg.mcpReadOnly());
    refreshMcpStatus();
    refreshCloudList();

    const QString cfgLang = TranslationManager::instance().configuredLanguage();
    const int langIdx = m_langCombo->findData(cfgLang);
    if (langIdx >= 0) {
        m_langCombo->setCurrentIndex(langIdx);
    }

    for (const auto& entry : ShortcutManager::entries()) {
        if (auto* edit = m_scEdits.value(entry.id, nullptr)) {
            edit->setKeySequence(ShortcutManager::instance().sequence(entry.id));
        }
    }

    updateAccentSwatches();
    m_syncing = false;
}

void SettingsWindow::syncViewState(bool iconsMode, bool showHidden)
{
    m_syncing = true;
    m_viewCombo->setCurrentIndex(iconsMode ? 1 : 0);
    m_hiddenSwitch->setChecked(showHidden);
    m_syncing = false;
}

void SettingsWindow::updateAccentSwatches()
{
    const bool dark = LiquidGlassManager::instance().isDarkEffective();
    const QString activeId = LiquidGlassManager::instance().accentPreset();
    const auto& presets = LiquidGlassManager::accentPresets();

    for (QToolButton* btn : m_accentButtons) {
        const QString id = btn->property("accentId").toString();
        QColor col(QStringLiteral("#60cdff"));
        for (const auto& p : presets) {
            if (p.id == id) {
                col = dark ? p.darkColor : p.lightColor;
                break;
            }
        }
        const bool active = (id == activeId);
        btn->setStyleSheet(QStringLiteral(
            "QToolButton { background: %1; border-radius: 14px; border: 2px solid %2; padding: 0; }")
            .arg(col.name(), active ? (dark ? QStringLiteral("#ffffff") : QStringLiteral("#0f172a"))
                                    : QStringLiteral("transparent")));
        btn->setIcon(active ? fluentIcon(QStringLiteral("check"), dark ? QColor(15, 23, 42) : QColor(255, 255, 255), 14)
                            : QIcon());
    }
}

void SettingsWindow::retranslateUi()
{
    m_syncing = true;
    setWindowTitle(QStringLiteral("PandaManager — ") + trKey("settings.title"));

    for (int i = 0; i < m_navList->count(); ++i) {
        auto* item = m_navList->item(i);
        const QString key = item->data(Qt::UserRole + 1).toString();
        if (!key.isEmpty()) {
            item->setText(trKey(key));
        }
    }

    m_appearanceTitle->setText(trKey("settings.section.appearance"));
    m_themeLabel->setText(trKey("settings.theme"));
    m_themeCombo->setItemText(0, trKey("settings.theme.auto"));
    m_themeCombo->setItemText(1, trKey("settings.theme.dark"));
    m_themeCombo->setItemText(2, trKey("settings.theme.light"));
    m_glassLabel->setText(trKey("settings.glass"));
    m_opacityLabel->setText(trKey("settings.glass_opacity"));
    m_accentLabel->setText(trKey("settings.accent"));
    m_animLabel->setText(trKey("settings.animations"));
    m_animSpeedLabel->setText(trKey("settings.anim_speed"));
    m_animSpeedCombo->setItemText(0, trKey("settings.anim.fast"));
    m_animSpeedCombo->setItemText(1, trKey("settings.anim.balanced"));
    m_animSpeedCombo->setItemText(2, trKey("settings.anim.smooth"));

    m_explorerTitle->setText(trKey("settings.section.explorer"));
    m_viewLabel->setText(trKey("settings.default_view"));
    m_viewCombo->setItemText(0, trKey("cmd.view_details"));
    m_viewCombo->setItemText(1, trKey("cmd.view_icons"));
    m_densityLabel->setText(trKey("settings.row_density"));
    m_densityCombo->setItemText(0, trKey("settings.density.compact"));
    m_densityCombo->setItemText(1, trKey("settings.density.comfortable"));
    m_densityCombo->setItemText(2, trKey("settings.density.spacious"));
    m_iconSizeLabel->setText(trKey("settings.icon_size"));
    m_hiddenLabel->setText(trKey("settings.show_hidden"));
    m_confirmDeleteLabel->setText(trKey("settings.confirm_delete"));
    m_startSplitLabel->setText(trKey("settings.start_split"));

    m_shortcutsTitle->setText(trKey("settings.section.shortcuts"));
    m_btnResetSc->setText(trKey("settings.reset_shortcuts"));
    for (const auto& entry : ShortcutManager::entries()) {
        if (auto* lbl = m_scLabels.value(entry.id, nullptr)) {
            lbl->setText(trKey(entry.trKeyName));
        }
    }

    m_cloudTitle->setText(trKey("settings.section.cloud"));
    m_cloudAdaptiveLabel->setText(trKey("cloud.adaptive_title"));
    m_cloudAdaptiveSub->setText(trKey("cloud.adaptive_sub"));
    m_cloudActionLabel->setText(trKey("cloud.action_label"));
    m_btnToggleCloud->setText(trKey("cloud.toggle_conn"));
    m_btnAddCloud->setText(trKey("cloud.add_btn"));
    m_btnDelCloud->setText(trKey("cmd.delete"));
    refreshCloudList();

    m_mcpTitle->setText(trKey("settings.section.mcp"));
    m_mcpTcpLabel->setText(trKey("mcp.enable_tcp"));
    m_mcpRoLabel->setText(trKey("mcp.read_only"));
    m_btnCopyMcp->setText(trKey("mcp.copy_json"));
    refreshMcpStatus();

    m_languageTitle->setText(trKey("settings.section.language"));
    m_languageLabel->setText(trKey("settings.language_label"));
    m_langCombo->setItemText(0, trKey("action.lang_auto"));

    m_aboutTitle->setText(trKey("settings.section.about"));
    m_aboutSummary->setText(trKey("settings.about_summary"));
    m_githubBtn->setText(trKey("settings.open_github"));
    m_kofiBtn->setText(trKey("settings.donate_kofi"));
    m_syncing = false;
}

void SettingsWindow::applyTheme()
{
    const auto& lg = LiquidGlassManager::instance();
    const bool dark = lg.isDarkEffective();
    lg.applyToWindow(this, lg.isEnabled());
    setStyleSheet(lg.buildStyleSheet(dark, lg.isEnabled()));
    updateAccentSwatches();
    m_navList->viewport()->update();
    update();
}

void SettingsWindow::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    LiquidGlassManager::instance().applyToWindow(this, LiquidGlassManager::instance().isEnabled());
}

void SettingsWindow::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);
    QPainter p(this);
    LiquidGlassManager::instance().paintGlassBackdrop(
        p, rect(),
        LiquidGlassManager::instance().isDarkEffective(),
        LiquidGlassManager::instance().isEnabled(),
        0);
}

} // namespace PandaManager
