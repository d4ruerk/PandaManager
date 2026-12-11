// SPDX-License-Identifier: GPL-3.0-or-later
// PandaManager v1.0.0 — created by d4ruerk
// https://github.com/d4ruerk/PandaManager

#include <QAbstractFileIconProvider>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEasingCurve>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPaintEvent>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QShowEvent>
#include <QSizePolicy>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QStack>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QStyleHints>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include "AdaptiveCloudManager.hpp"
#include "AuditLog.hpp"
#include "FastSearchEngine.hpp"
#include "LiquidGlassStyle.hpp"
#include "McpServer.hpp"
#include "MediaStudioDialog.hpp"
#include "SafeFileOps.hpp"
#include "SettingsWindow.hpp"
#include "TranslationManager.hpp"

using PandaManager::AdaptiveCloudManager;
using PandaManager::AddCloudServiceDialog;
using PandaManager::CloudServiceRegistry;
using PandaManager::FastSearchEngine;
using PandaManager::FluentListView;
using PandaManager::FluentSidebarDelegate;
using PandaManager::FluentTreeView;
using PandaManager::LiquidGlassManager;
using PandaManager::McpServer;
using PandaManager::MediaStudioDialog;
using PandaManager::SafeFileOps::formatByteSize;
using PandaManager::SafeFileOps::safeCopyDir;
using PandaManager::SafeFileOps::safeCopyFile;
using PandaManager::SafeFileOps::safeMoveDir;
using PandaManager::SafeFileOps::safeMoveFile;
using PandaManager::SafeFileOps::uniqueDestinationPath;
using PandaManager::SettingsWindow;
using PandaManager::ShortcutManager;
using PandaManager::TranslationManager;
using PandaManager::trKey;

// ─────────────────────────────────────────────────────────────────────────────
// DirFilterProxyModel — zero-scan in-directory filter + optional recursive hits
// ─────────────────────────────────────────────────────────────────────────────
class DirFilterProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
public:
    explicit DirFilterProxyModel(QObject* parent = nullptr)
        : QSortFilterProxyModel(parent)
    {
        setRecursiveFilteringEnabled(false);
        setDynamicSortFilter(true);
    }

    void setActiveRoot(const QModelIndex& sourceRoot)
    {
        beginFilterChange();
        m_activeRoot = sourceRoot;
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
    }

    void setNamePattern(const QString& pattern)
    {
        const QString trimmed = pattern.trimmed();
        if (m_pattern == trimmed) {
            return;
        }
        beginFilterChange();
        m_pattern = trimmed;
        if (m_pattern.contains(QLatin1Char('*')) || m_pattern.contains(QLatin1Char('?'))) {
            m_regex = QRegularExpression(
                QRegularExpression::wildcardToRegularExpression(m_pattern),
                QRegularExpression::CaseInsensitiveOption);
            m_useRegex = true;
        } else {
            m_useRegex = false;
        }
        endFilterChange(QSortFilterProxyModel::Direction::Rows);
    }

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override
    {
        if (m_pattern.isEmpty() || !m_activeRoot.isValid() || sourceParent != m_activeRoot) {
            return true;
        }
        const QModelIndex idx = sourceModel()->index(sourceRow, 0, sourceParent);
        const QString name = idx.data(Qt::DisplayRole).toString();
        if (m_useRegex) {
            return m_regex.match(name).hasMatch();
        }
        return name.contains(m_pattern, Qt::CaseInsensitive);
    }

private:
    QPersistentModelIndex m_activeRoot;
    QString               m_pattern;
    QRegularExpression    m_regex;
    bool                  m_useRegex = false;
};

// ─────────────────────────────────────────────────────────────────────────────
// AddressBar — Foto 1 fixed (no left icon inside bar), balanced pill
// ─────────────────────────────────────────────────────────────────────────────
class AddressBar : public QWidget {
    Q_OBJECT
public:
    explicit AddressBar(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        setFixedHeight(34);
        setAttribute(Qt::WA_StyledBackground, true);
        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(10, 2, 10, 2);
        lay->setSpacing(2);

        m_breadcrumb = new QWidget(this);
        m_breadcrumbLayout = new QHBoxLayout(m_breadcrumb);
        m_breadcrumbLayout->setContentsMargins(0, 0, 0, 0);
        m_breadcrumbLayout->setSpacing(0);

        m_lineEdit = new QLineEdit(this);
        m_lineEdit->setFrame(false);
        m_lineEdit->hide();

        lay->addWidget(m_breadcrumb, 1);
        lay->addWidget(m_lineEdit, 1);

        m_breadcrumb->installEventFilter(this);

        connect(m_lineEdit, &QLineEdit::returnPressed, this, [this] {
            const QString path = m_lineEdit->text().trimmed();
            if (QDir(path).exists()) {
                m_lineEdit->setStyleSheet(QString());
                const QString abs = QDir(path).absolutePath();
                emit pathEntered(abs);
                setPath(abs);
            } else {
                m_lineEdit->setStyleSheet(QStringLiteral(
                    "QLineEdit { border: 1px solid #ef4444; border-radius: 6px; }"));
                QTimer::singleShot(1400, m_lineEdit, [this] {
                    m_lineEdit->setStyleSheet(QString());
                });
            }
            switchToBreadcrumb();
        });

        auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), m_lineEdit);
        esc->setContext(Qt::WidgetShortcut);
        connect(esc, &QShortcut::activated, this, &AddressBar::switchToBreadcrumb);

        retranslateUi();
    }

    void setPath(const QString& path)
    {
        if (m_currentPath == path && !m_breadcrumbSegments.isEmpty()) {
            return;
        }
        m_currentPath = path;
        m_lineEdit->setText(path);
        rebuildBreadcrumb();
    }

    void focusEdit()
    {
        switchToEdit();
    }

    void retranslateUi()
    {
        m_lineEdit->setPlaceholderText(trKey("addr.placeholder"));
        m_lineEdit->setAccessibleName(trKey("addr.accessible"));
        setAccessibleName(trKey("addr.accessible"));
        for (auto* btn : m_breadcrumbSegments) {
            btn->setAccessibleName(trKey("addr.nav_to").arg(btn->text()));
        }
    }

    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (obj == m_breadcrumb && event->type() == QEvent::MouseButtonPress) {
            switchToEdit();
            return true;
        }
        return QWidget::eventFilter(obj, event);
    }

signals:
    void pathEntered(const QString& path);
    void pathSegmentClicked(const QString& path);

private slots:
    void switchToEdit()
    {
        m_breadcrumb->hide();
        m_lineEdit->show();
        m_lineEdit->setText(m_currentPath);
        m_lineEdit->setFocus();
        m_lineEdit->selectAll();
    }

    void switchToBreadcrumb()
    {
        m_lineEdit->hide();
        m_breadcrumb->show();
    }

private:
    void rebuildBreadcrumb()
    {
        m_breadcrumbSegments.clear();
        QLayoutItem* item = nullptr;
        while ((item = m_breadcrumbLayout->takeAt(0)) != nullptr) {
            if (item->widget()) {
                item->widget()->deleteLater();
            }
            delete item;
        }

        const QString normalized = QDir::fromNativeSeparators(m_currentPath);
        const QStringList parts = normalized.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        const bool isWindowsDrive = (!parts.isEmpty() && parts.first().size() == 2 && parts.first().at(1) == QLatin1Char(':'));

        QString accumulated;
        int startIdx = 0;
        if (isWindowsDrive) {
            const QString drive = parts.first();
            accumulated = drive + QLatin1Char('/');
            m_breadcrumbLayout->addWidget(makeSegmentButton(drive, accumulated));
            startIdx = 1;
        } else {
            accumulated = QStringLiteral("/");
            m_breadcrumbLayout->addWidget(makeSegmentButton(QStringLiteral("/"), QStringLiteral("/")));
        }

        for (int i = startIdx; i < parts.size(); ++i) {
            const QString& part = parts.at(i);
            auto* chevron = new QLabel(QStringLiteral("›"), m_breadcrumb);
            m_breadcrumbLayout->addWidget(chevron);

            accumulated += part + QLatin1Char('/');
            auto* btn = makeSegmentButton(part, QDir::cleanPath(accumulated));
            m_breadcrumbLayout->addWidget(btn);
        }
        m_breadcrumbLayout->addStretch(1);
    }

    QToolButton* makeSegmentButton(const QString& label, const QString& path)
    {
        auto* btn = new QToolButton(m_breadcrumb);
        btn->setText(label);
        btn->setAutoRaise(true);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setAccessibleName(trKey("addr.nav_to").arg(label));
        m_breadcrumbSegments.append(btn);
        connect(btn, &QToolButton::clicked, this, [this, path] {
            emit pathSegmentClicked(path);
        });
        return btn;
    }

    QWidget*            m_breadcrumb       = nullptr;
    QHBoxLayout*        m_breadcrumbLayout = nullptr;
    QLineEdit*          m_lineEdit         = nullptr;
    QList<QToolButton*> m_breadcrumbSegments;
    QString             m_currentPath;
};

// ─────────────────────────────────────────────────────────────────────────────
// PandaFilePane — single Explorer tab view (Details, Icons, or Recursive Search)
// ─────────────────────────────────────────────────────────────────────────────
class PandaFilePane : public QWidget {
    Q_OBJECT
public:
    enum class ViewMode { Details, Icons };

    explicit PandaFilePane(QFileSystemModel* sharedModel,
                           const QString& initialPath,
                           QWidget* parent = nullptr)
        : QWidget(parent)
        , m_model(sharedModel)
    {
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        m_proxy = new DirFilterProxyModel(this);
        m_proxy->setSourceModel(m_model);

        m_viewStack = new QStackedWidget(this);

        // 0: Details View (FluentTreeView -> seamless full-row pill, transparent scrollbars)
        m_treeView = new FluentTreeView(m_viewStack);
        m_treeView->setModel(m_proxy);
        m_treeView->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_treeView->setDragEnabled(true);
        m_treeView->setDragDropMode(QAbstractItemView::DragDrop);
        m_treeView->setDragDropOverwriteMode(false);
        m_treeView->setDefaultDropAction(Qt::MoveAction);
        m_treeView->setAcceptDrops(true);
        m_treeView->setDropIndicatorShown(true);
        m_treeView->viewport()->setAcceptDrops(true);
        m_treeView->viewport()->installEventFilter(this);
        m_treeView->setSortingEnabled(true);
        m_treeView->setAlternatingRowColors(false);
        m_treeView->setAnimated(false);
        m_treeView->setUniformRowHeights(true);
        m_treeView->setIndentation(16);
        m_treeView->header()->setSectionResizeMode(QHeaderView::Interactive);
        m_treeView->header()->setDefaultSectionSize(150);
        m_treeView->setContextMenuPolicy(Qt::CustomContextMenu);
        m_treeView->setColumnWidth(0, 320);
        m_treeView->setColumnWidth(1, 100);
        m_treeView->setColumnWidth(2, 145);
        m_treeView->setColumnWidth(3, 155);

        // 1: Icons View (FluentListView -> supports bidirectional external/internal drag-and-drop)
        m_iconView = new FluentListView(m_viewStack);
        m_iconView->setObjectName(QStringLiteral("IconFileView"));
        m_iconView->setModel(m_proxy);
        m_iconView->setSelectionModel(m_treeView->selectionModel());
        m_iconView->setViewMode(QListView::IconMode);
        m_iconView->setLayoutMode(QListView::Batched);
        m_iconView->setBatchSize(128);
        m_iconView->setUniformItemSizes(true);
        m_iconView->setResizeMode(QListView::Adjust);
        m_iconView->setWordWrap(true);
        m_iconView->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_iconView->setDragEnabled(true);
        m_iconView->setDragDropMode(QAbstractItemView::DragDrop);
        m_iconView->setAcceptDrops(true);
        m_iconView->viewport()->setAcceptDrops(true);
        m_iconView->viewport()->installEventFilter(this);
        m_iconView->setContextMenuPolicy(Qt::CustomContextMenu);
        applyIconMetrics();

        // 2: Fast RAM Search Results View
        m_searchList = new QListWidget(m_viewStack);
        m_searchList->setObjectName(QStringLiteral("IconFileView"));
        m_searchList->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_searchList->setUniformItemSizes(true);

        m_viewStack->addWidget(m_treeView);   // 0
        m_viewStack->addWidget(m_iconView);   // 1
        m_viewStack->addWidget(m_searchList); // 2
        lay->addWidget(m_viewStack);

        m_fadeEffect = new QGraphicsOpacityEffect(m_viewStack);
        m_fadeEffect->setOpacity(1.0);
        m_fadeEffect->setEnabled(false);
        m_viewStack->setGraphicsEffect(m_fadeEffect);

        m_navAnim = new QPropertyAnimation(m_fadeEffect, "opacity", this);
        m_navAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_navAnim, &QPropertyAnimation::finished, this, [this] {
            m_fadeEffect->setEnabled(false);
        });

        m_statsTimer = new QTimer(this);
        m_statsTimer->setSingleShot(true);
        m_statsTimer->setInterval(30);
        connect(m_statsTimer, &QTimer::timeout, this, &PandaFilePane::statsChanged);

        connect(m_model, &QFileSystemModel::directoryLoaded, this, [this](const QString& loaded) {
            if (loaded == m_currentPath) {
                m_statsTimer->start();
            }
        });
        connect(m_proxy, &QAbstractItemModel::rowsInserted, this, [this] { m_statsTimer->start(); });
        connect(m_proxy, &QAbstractItemModel::rowsRemoved,  this, [this] { m_statsTimer->start(); });
        connect(m_treeView->selectionModel(), &QItemSelectionModel::selectionChanged,
                this, [this] { m_statsTimer->start(); });
        connect(m_searchList, &QListWidget::itemSelectionChanged, this, [this] { m_statsTimer->start(); });

        m_searchEngine = new FastSearchEngine(this);
        connect(m_searchEngine, &FastSearchEngine::resultsReady, this,
                [this](quint64 id, const QStringList& paths) {
            if (id != m_activeSearchId || m_searchQuery.isEmpty()) {
                return;
            }
            m_searchList->clear();
            for (const QString& p : paths) {
                const QFileInfo fi(p);
                auto* item = new QListWidgetItem(
                    m_model->iconProvider()
                        ? m_model->iconProvider()->icon(fi)
                        : QIcon(),
                    fi.fileName() + QStringLiteral("   —   ") + fi.absolutePath(),
                    m_searchList);
                item->setData(Qt::UserRole, p);
                item->setToolTip(p);
            }
            m_viewStack->setCurrentIndex(2);
            m_statsTimer->start();
        });

        // Pane-scoped editing shortcuts
        auto* del = new QShortcut(QKeySequence(Qt::Key_Delete), this);
        del->setContext(Qt::WidgetWithChildrenShortcut);
        connect(del, &QShortcut::activated, this, &PandaFilePane::deleteSelected);

        auto* ctrlC = new QShortcut(QKeySequence::Copy, this);
        ctrlC->setContext(Qt::WidgetWithChildrenShortcut);
        connect(ctrlC, &QShortcut::activated, this, [this] { copySelectedToClipboard(false); });

        auto* ctrlX = new QShortcut(QKeySequence::Cut, this);
        ctrlX->setContext(Qt::WidgetWithChildrenShortcut);
        connect(ctrlX, &QShortcut::activated, this, [this] { copySelectedToClipboard(true); });

        auto* ctrlV = new QShortcut(QKeySequence::Paste, this);
        ctrlV->setContext(Qt::WidgetWithChildrenShortcut);
        connect(ctrlV, &QShortcut::activated, this, &PandaFilePane::pasteFromClipboard);

        auto onActivated = [this](const QModelIndex& idx) {
            const QModelIndex src = m_proxy->mapToSource(idx);
            const QString path = m_model->filePath(src);
            if (m_model->isDir(src)) {
                navigateTo(path);
            } else {
                emit fileActivated(path);
            }
        };
        connect(m_treeView, &QTreeView::activated, this, onActivated);
        connect(m_iconView, &QListView::activated, this, onActivated);
        connect(m_searchList, &QListWidget::itemActivated, this, [this](QListWidgetItem* item) {
            const QString path = item->data(Qt::UserRole).toString();
            if (QFileInfo(path).isDir()) {
                m_searchQuery.clear();
                navigateTo(path);
            } else {
                emit fileActivated(path);
            }
        });

        connect(m_treeView, &QTreeView::pressed, this, [this] { emit paneFocused(); });
        connect(m_iconView, &QListView::pressed, this, [this] { emit paneFocused(); });
        connect(m_searchList, &QListWidget::itemPressed, this, [this] { emit paneFocused(); });

        connect(m_treeView, &QTreeView::customContextMenuRequested, this, [this](const QPoint& p) {
            showContextMenu(m_treeView, p);
        });
        connect(m_iconView, &QListView::customContextMenuRequested, this, [this](const QPoint& p) {
            showContextMenu(m_iconView, p);
        });

        const QString startDir = (!initialPath.isEmpty() && QDir(initialPath).exists())
            ? QDir::cleanPath(initialPath)
            : QDir::homePath();
        doNavigate(startDir, false);
    }

    void applyIconMetrics()
    {
        const int sz = LiquidGlassManager::instance().iconSize();
        m_iconView->setIconSize(QSize(sz, sz));
        m_iconView->setGridSize(QSize(sz + 50, sz + 46));
        m_treeView->doItemsLayout();
    }

    QFileSystemModel*    model() const { return m_model; }
    DirFilterProxyModel* proxy() const { return m_proxy; }
    QAbstractItemView*   activeView() const
    {
        if (m_viewStack->currentIndex() == 2) return m_searchList;
        return m_viewMode == ViewMode::Details
            ? static_cast<QAbstractItemView*>(m_treeView)
            : static_cast<QAbstractItemView*>(m_iconView);
    }
    QString  currentPath() const { return m_currentPath; }
    QString  tabTitle() const
    {
        const QFileInfo fi(m_currentPath);
        return fi.fileName().isEmpty() ? m_currentPath : fi.fileName();
    }
    ViewMode viewMode() const { return m_viewMode; }

    void setViewMode(ViewMode mode)
    {
        m_viewMode = mode;
        if (m_viewStack->currentIndex() != 2) {
            m_viewStack->setCurrentIndex(mode == ViewMode::Details ? 0 : 1);
            playFade();
        }
    }

    int itemCount() const
    {
        if (m_viewStack->currentIndex() == 2) {
            return m_searchList->count();
        }
        const QModelIndex srcRoot = m_model->index(m_currentPath);
        const QModelIndex proxyRoot = m_proxy->mapFromSource(srcRoot);
        return proxyRoot.isValid() ? m_proxy->rowCount(proxyRoot) : 0;
    }

    int selectedCount() const
    {
        if (m_viewStack->currentIndex() == 2) {
            return static_cast<int>(m_searchList->selectedItems().size());
        }
        return static_cast<int>(m_treeView->selectionModel()->selectedRows().size());
    }

    qint64 selectedTotalBytes() const
    {
        qint64 total = 0;
        if (m_viewStack->currentIndex() == 2) {
            for (const auto* item : m_searchList->selectedItems()) {
                const QFileInfo fi(item->data(Qt::UserRole).toString());
                if (fi.isFile()) total += fi.size();
            }
            return total;
        }
        for (const auto& proxyIdx : m_treeView->selectionModel()->selectedRows()) {
            const QModelIndex src = m_proxy->mapToSource(proxyIdx);
            if (!m_model->isDir(src)) {
                total += m_model->size(src);
            }
        }
        return total;
    }

    QString currentSelectedFilePath() const
    {
        if (m_viewStack->currentIndex() == 2) {
            auto* item = m_searchList->currentItem();
            return item ? item->data(Qt::UserRole).toString() : QString();
        }
        const QModelIndex proxyIdx = activeView()->currentIndex();
        if (!proxyIdx.isValid()) return {};
        return m_model->filePath(m_proxy->mapToSource(proxyIdx));
    }

    void navigateTo(const QString& path)
    {
        const QString clean = QDir::cleanPath(path);
        if (!QDir(clean).exists() || clean == m_currentPath) {
            return;
        }
        m_backStack.push(m_currentPath);
        m_forwardStack.clear();
        doNavigate(clean, true);
    }

    void goBack()
    {
        if (m_backStack.isEmpty()) return;
        m_forwardStack.push(m_currentPath);
        doNavigate(m_backStack.pop(), true);
    }

    void goForward()
    {
        if (m_forwardStack.isEmpty()) return;
        m_backStack.push(m_currentPath);
        doNavigate(m_forwardStack.pop(), true);
    }

    void goUp()
    {
        QDir dir(m_currentPath);
        if (dir.cdUp()) {
            navigateTo(dir.absolutePath());
        }
    }

    void refresh()
    {
        m_searchEngine->clearCache();
        doNavigate(m_currentPath, true);
    }

    void setFilter(const QString& pattern, bool deepSearch)
    {
        m_searchQuery = pattern.trimmed();
        if (m_searchQuery.isEmpty() || !deepSearch) {
            m_searchEngine->cancelSearch();
            m_proxy->setNamePattern(m_searchQuery);
            m_viewStack->setCurrentIndex(m_viewMode == ViewMode::Details ? 0 : 1);
            m_statsTimer->start();
            return;
        }
        // Fast RAM-cached recursive search (zero SSD index writes)
        ++m_activeSearchId;
        m_searchEngine->startAsyncSearch(m_currentPath, m_searchQuery, true, 400);
    }

    bool canGoBack()    const { return !m_backStack.isEmpty(); }
    bool canGoForward() const { return !m_forwardStack.isEmpty(); }

public slots:
    void startRename()
    {
        const QModelIndex idx = activeView()->currentIndex();
        if (idx.isValid() && m_viewStack->currentIndex() != 2) {
            activeView()->edit(idx);
        }
    }

    void deleteSelected()
    {
        if (m_viewStack->currentIndex() == 2) return;
        const auto selected = m_treeView->selectionModel()->selectedRows();
        if (selected.isEmpty()) return;

        if (LiquidGlassManager::instance().confirmDelete()) {
            const int ans = QMessageBox::question(
                this,
                trKey("dlg.delete_title"),
                trKey("dlg.delete_prompt").arg(selected.size()),
                QMessageBox::Yes | QMessageBox::No);
            if (ans != QMessageBox::Yes) return;
        }
        for (const auto& proxyIdx : selected) {
            const QModelIndex src = m_proxy->mapToSource(proxyIdx);
            const QString path = m_model->filePath(src);
            if (m_model->isDir(src)) {
                QDir(path).removeRecursively();
            } else {
                QFile::remove(path);
            }
        }
    }

    void copySelectedToClipboard(bool cut)
    {
        if (m_viewStack->currentIndex() == 2) return;
        const auto selected = m_treeView->selectionModel()->selectedRows();
        if (selected.isEmpty()) return;

        QList<QUrl> urls;
        urls.reserve(selected.size());
        for (const auto& proxyIdx : selected) {
            const QModelIndex src = m_proxy->mapToSource(proxyIdx);
            urls << QUrl::fromLocalFile(m_model->filePath(src));
        }
        auto* mime = new QMimeData();
        mime->setUrls(urls);
        if (cut && !urls.isEmpty()) {
            mime->setData(QStringLiteral("x-special/gnome-copied-files"),
                          QByteArray("cut\n") + urls.first().toLocalFile().toUtf8());
        }
        QApplication::clipboard()->setMimeData(mime);
    }

    void pasteFromClipboard()
    {
        const QMimeData* mime = QApplication::clipboard()->mimeData();
        if (!mime || !mime->hasUrls()) return;
        const bool cut = mime->data(QStringLiteral("x-special/gnome-copied-files")).startsWith("cut");
        for (const QUrl& url : mime->urls()) {
            if (!url.isLocalFile()) continue;
            const QString src = url.toLocalFile();
            const QString dst = uniqueDestinationPath(m_currentPath, QFileInfo(src).fileName());
            QString err;
            const bool ok = QFileInfo(src).isDir()
                ? (cut ? safeMoveDir(src, dst, &err) : safeCopyDir(src, dst, &err))
                : (cut ? safeMoveFile(src, dst, &err) : safeCopyFile(src, dst, true, &err));
            if (!ok) {
                QMessageBox::warning(this, QStringLiteral("PandaManager"), err);
            }
        }
        if (cut) {
            QApplication::clipboard()->clear();
        }
    }

    void createNewFolder()
    {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this,
            trKey("ctx.new_folder"),
            trKey("dlg.folder_name"),
            QLineEdit::Normal,
            trKey("dlg.new_folder_default"),
            &ok);
        if (!ok || name.trimmed().isEmpty()) return;
        QDir(m_currentPath).mkdir(name.trimmed());
    }

signals:
    void pathChanged(const QString& path);
    void fileActivated(const QString& path);
    void statsChanged();
    void paneFocused();

protected:
    bool eventFilter(QObject* obj, QEvent* event) override
    {
        QAbstractItemView* targetView = nullptr;
        if (obj == m_treeView->viewport()) {
            targetView = m_treeView;
        } else if (obj == m_iconView->viewport()) {
            targetView = m_iconView;
        } else {
            return QWidget::eventFilter(obj, event);
        }

        switch (event->type()) {
        case QEvent::DragEnter: {
            auto* e = static_cast<QDragEnterEvent*>(event);
            if (e->mimeData()->hasUrls()) {
                e->setDropAction(e->modifiers() & Qt::ControlModifier
                                 ? Qt::CopyAction : Qt::MoveAction);
                e->accept();
            } else {
                e->ignore();
            }
            return true;
        }
        case QEvent::DragMove: {
            auto* e = static_cast<QDragMoveEvent*>(event);
            if (e->mimeData()->hasUrls()) {
                e->setDropAction(e->modifiers() & Qt::ControlModifier
                                 ? Qt::CopyAction : Qt::MoveAction);
                e->accept();
            } else {
                e->ignore();
            }
            return true;
        }
        case QEvent::Drop: {
            auto* e = static_cast<QDropEvent*>(event);
            if (!e->mimeData()->hasUrls()) {
                e->ignore();
                return true;
            }
            const bool copy = (e->modifiers() & Qt::ControlModifier) ||
                              (e->dropAction() == Qt::CopyAction);
            QString destDir = m_currentPath;
            const QModelIndex proxyIdx = targetView->indexAt(e->position().toPoint());
            if (proxyIdx.isValid()) {
                const QModelIndex srcIdx = m_proxy->mapToSource(proxyIdx);
                if (m_model->isDir(srcIdx)) {
                    destDir = m_model->filePath(srcIdx);
                }
            }
            dropFiles(e->mimeData()->urls(), destDir, copy);
            e->acceptProposedAction();
            return true;
        }
        default:
            break;
        }
        return QWidget::eventFilter(obj, event);
    }

private:
    void playFade()
    {
        const int dur = LiquidGlassManager::instance().effectiveAnimDuration(150);
        if (dur <= 0 || !m_navAnim) return;
        m_navAnim->stop();
        m_fadeEffect->setEnabled(true);
        m_navAnim->setDuration(dur);
        m_navAnim->setStartValue(0.68);
        m_navAnim->setEndValue(1.0);
        m_navAnim->start();
    }

    void showContextMenu(QAbstractItemView* view, const QPoint& pos)
    {
        const QModelIndex proxyIdx = view->indexAt(pos);
        QMenu menu(view);

        if (proxyIdx.isValid()) {
            const QModelIndex src = m_proxy->mapToSource(proxyIdx);
            const QString path = m_model->filePath(src);
            const bool isDir = m_model->isDir(src);

            if (isDir) {
                auto* openAct = menu.addAction(trKey("ctx.open"));
                connect(openAct, &QAction::triggered, this, [this, path] { navigateTo(path); });
            } else {
                auto* openAct = menu.addAction(trKey("ctx.open"));
                connect(openAct, &QAction::triggered, this, [path] {
                    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
                });
                auto* qlAct = menu.addAction(trKey("ctx.quicklook"));
                connect(qlAct, &QAction::triggered, this, [this, path] { emit fileActivated(path); });
            }

            menu.addSeparator();
            auto* cutAct  = menu.addAction(trKey("cmd.cut"));
            auto* copyAct = menu.addAction(trKey("cmd.copy"));
            connect(cutAct,  &QAction::triggered, this, [this] { copySelectedToClipboard(true); });
            connect(copyAct, &QAction::triggered, this, [this] { copySelectedToClipboard(false); });
            menu.addSeparator();
            auto* renameAct = menu.addAction(trKey("ctx.rename_key"));
            connect(renameAct, &QAction::triggered, this, &PandaFilePane::startRename);
            auto* delAct = menu.addAction(trKey("ctx.delete_key"));
            connect(delAct, &QAction::triggered, this, &PandaFilePane::deleteSelected);
            menu.addSeparator();
        }

        auto* pasteAct = menu.addAction(trKey("cmd.paste"));
        const QMimeData* clip = QApplication::clipboard()->mimeData();
        pasteAct->setEnabled(clip && !clip->urls().isEmpty());
        connect(pasteAct, &QAction::triggered, this, &PandaFilePane::pasteFromClipboard);
        menu.addSeparator();
        auto* newFolderAct = menu.addAction(trKey("ctx.new_folder"));
        connect(newFolderAct, &QAction::triggered, this, &PandaFilePane::createNewFolder);

        menu.exec(view->viewport()->mapToGlobal(pos));
    }

    void dropFiles(const QList<QUrl>& urls, const QString& destDir, bool copy)
    {
        for (const QUrl& url : urls) {
            if (!url.isLocalFile()) continue;
            const QString src = url.toLocalFile();
            const QString dst = uniqueDestinationPath(destDir, QFileInfo(src).fileName());
            QString err;
            const bool ok = QFileInfo(src).isDir()
                ? (copy ? safeCopyDir(src, dst, &err) : safeMoveDir(src, dst, &err))
                : (copy ? safeCopyFile(src, dst, true, &err) : safeMoveFile(src, dst, &err));
            if (!ok) {
                QMessageBox::warning(this, QStringLiteral("PandaManager"), err);
            }
        }
    }

    void doNavigate(const QString& path, bool animate)
    {
        m_currentPath = path;
        const QModelIndex srcIdx = m_model->index(path);
        m_proxy->setActiveRoot(srcIdx);
        const QModelIndex proxyRoot = m_proxy->mapFromSource(srcIdx);
        m_treeView->setRootIndex(proxyRoot);
        m_iconView->setRootIndex(proxyRoot);
        if (m_viewStack->currentIndex() == 2) {
            m_viewStack->setCurrentIndex(m_viewMode == ViewMode::Details ? 0 : 1);
        }

        if (animate) {
            playFade();
        }

        emit pathChanged(path);
        m_statsTimer->start();
    }

    QFileSystemModel*       m_model          = nullptr;
    DirFilterProxyModel*    m_proxy          = nullptr;
    QStackedWidget*         m_viewStack      = nullptr;
    FluentTreeView*         m_treeView       = nullptr;
    FluentListView*         m_iconView       = nullptr;
    QListWidget*            m_searchList     = nullptr;
    FastSearchEngine*       m_searchEngine   = nullptr;
    quint64                 m_activeSearchId = 0;
    QString                 m_searchQuery;
    QGraphicsOpacityEffect* m_fadeEffect     = nullptr;
    QPropertyAnimation*     m_navAnim        = nullptr;
    QTimer*                 m_statsTimer     = nullptr;
    ViewMode                m_viewMode       = ViewMode::Details;
    QString                 m_currentPath;
    QStack<QString>         m_backStack;
    QStack<QString>         m_forwardStack;
};

// ─────────────────────────────────────────────────────────────────────────────
// PandaPaneContainer — Tabbed Explorer pane (Dolphin-style)
// ─────────────────────────────────────────────────────────────────────────────
class PandaPaneContainer : public QWidget {
    Q_OBJECT
public:
    explicit PandaPaneContainer(QFileSystemModel* sharedModel,
                                const QString& initialPath,
                                QWidget* parent = nullptr)
        : QWidget(parent)
        , m_sharedModel(sharedModel)
    {
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        m_tabs = new QTabWidget(this);
        m_tabs->setObjectName(QStringLiteral("PaneTabs"));
        m_tabs->setTabsClosable(true);
        m_tabs->setMovable(true);
        m_tabs->setDocumentMode(true);

        m_newTabBtn = new QToolButton(m_tabs);
        m_newTabBtn->setCursor(Qt::PointingHandCursor);
        m_newTabBtn->setAutoRaise(true);
        connect(m_newTabBtn, &QToolButton::clicked, this, [this] {
            const QString p = activePane() ? activePane()->currentPath() : QDir::homePath();
            addTab(p);
        });
        m_tabs->setCornerWidget(m_newTabBtn, Qt::TopRightCorner);

        connect(m_tabs, &QTabWidget::tabCloseRequested, this, &PandaPaneContainer::closeTab);
        connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
            emit activeTabChanged();
            emit paneFocused();
        });

        lay->addWidget(m_tabs);
        addTab(initialPath);
    }

    PandaFilePane* activePane() const
    {
        return qobject_cast<PandaFilePane*>(m_tabs->currentWidget());
    }

    int tabCount() const { return m_tabs->count(); }

    void addTab(const QString& path)
    {
        auto* pane = new PandaFilePane(m_sharedModel, path, m_tabs);
        pane->setViewMode(m_viewMode);
        const int idx = m_tabs->addTab(pane, pane->tabTitle());
        m_tabs->setCurrentIndex(idx);

        connect(pane, &PandaFilePane::paneFocused, this, &PandaPaneContainer::paneFocused);
        connect(pane, &PandaFilePane::fileActivated, this, &PandaPaneContainer::fileActivated);
        connect(pane, &PandaFilePane::statsChanged, this, [this, pane] {
            if (activePane() == pane) {
                emit statsChanged();
            }
        });
        connect(pane, &PandaFilePane::pathChanged, this, [this, pane](const QString&) {
            const int i = m_tabs->indexOf(pane);
            if (i >= 0) {
                m_tabs->setTabText(i, pane->tabTitle());
            }
            if (activePane() == pane) {
                emit activeTabChanged();
            }
        });
        m_tabs->setTabsClosable(m_tabs->count() > 1);
    }

    void closeTab(int idx)
    {
        if (m_tabs->count() <= 1 || idx < 0 || idx >= m_tabs->count()) return;
        QWidget* w = m_tabs->widget(idx);
        m_tabs->removeTab(idx);
        if (w) w->deleteLater();
        m_tabs->setTabsClosable(m_tabs->count() > 1);
        emit activeTabChanged();
    }

    void closeCurrentTab() { closeTab(m_tabs->currentIndex()); }

    void setViewMode(PandaFilePane::ViewMode mode)
    {
        m_viewMode = mode;
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto* p = qobject_cast<PandaFilePane*>(m_tabs->widget(i))) {
                p->setViewMode(mode);
            }
        }
    }

    void setFilter(const QString& pattern, bool deepSearch)
    {
        if (auto* p = activePane()) {
            p->setFilter(pattern, deepSearch);
        }
    }

    void applyIconMetrics()
    {
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (auto* p = qobject_cast<PandaFilePane*>(m_tabs->widget(i))) {
                p->applyIconMetrics();
            }
        }
    }

    void updateIcons(const QColor& fg)
    {
        m_newTabBtn->setIcon(PandaManager::fluentIcon(QStringLiteral("plus"), fg, 14));
    }

signals:
    void paneFocused();
    void activeTabChanged();
    void statsChanged();
    void fileActivated(const QString& path);

private:
    QFileSystemModel*       m_sharedModel = nullptr;
    QTabWidget*             m_tabs        = nullptr;
    QToolButton*            m_newTabBtn   = nullptr;
    PandaFilePane::ViewMode m_viewMode    = PandaFilePane::ViewMode::Details;
};

// ─────────────────────────────────────────────────────────────────────────────
// PandaMainWindow — Dolphin-organized Explorer + Detachable Desktop Windows
// ─────────────────────────────────────────────────────────────────────────────
class PandaMainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit PandaMainWindow(const QString& initialPath = QString(),
                             McpServer* sharedMcp = nullptr,
                             QWidget* parent = nullptr)
        : QMainWindow(parent)
        , m_mcpServer(sharedMcp)
        , m_studio(new MediaStudioDialog(this))
    {
        setWindowIcon(QIcon(QStringLiteral(":/icons/panda_icon.png")));
        setMinimumSize(1080, 640);
        resize(1300, 780);

        m_sharedModel = new QFileSystemModel(this);
#ifdef Q_OS_WIN
        m_sharedModel->setRootPath(QString());
#else
        m_sharedModel->setRootPath(QStringLiteral("/"));
#endif
        m_sharedModel->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);

        if (!m_mcpServer) {
            m_mcpServer = new McpServer(this);
            m_ownsMcp = true;
            syncMcpServer();
        }

        setupCommandBar();
        setupNavBar();
        setupSidebar();
        setupCentralArea(initialPath);
        setupStatusBar();
        setupGlobalShortcuts();

        retranslateUi();
        applyTheme();

        if (LiquidGlassManager::instance().startSplit()) {
            QTimer::singleShot(0, this, &PandaMainWindow::toggleSplitPane);
        }

        connect(&TranslationManager::instance(), &TranslationManager::languageChanged,
                this, &PandaMainWindow::retranslateUi);
        connect(&LiquidGlassManager::instance(), &LiquidGlassManager::appearanceChanged,
                this, &PandaMainWindow::applyTheme);
        connect(&LiquidGlassManager::instance(), &LiquidGlassManager::mcpConfigChanged,
                this, &PandaMainWindow::syncMcpServer);
        connect(&ShortcutManager::instance(), &ShortcutManager::shortcutsChanged,
                this, &PandaMainWindow::rebindShortcuts);
        connect(&CloudServiceRegistry::instance(), &CloudServiceRegistry::servicesChanged,
                this, &PandaMainWindow::rebuildSidebarItems);
        connect(&AdaptiveCloudManager::instance(), &AdaptiveCloudManager::serviceStateChanged,
                this, [this](const QString&, bool) { rebuildSidebarItems(); });
        connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged,
                this, &PandaMainWindow::applyTheme);
        connect(m_studio, &MediaStudioDialog::closedDialog, this, [this] {
            if (m_shortcuts.contains(QStringLiteral("quicklook"))) {
                m_shortcuts.value(QStringLiteral("quicklook"))->setEnabled(true);
            }
        });
    }

    void openSettingsWindow(bool showNow = true)
    {
        if (!m_settingsWin) {
            m_settingsWin = new SettingsWindow(m_mcpServer, this);
            connect(m_settingsWin, &SettingsWindow::viewModeChangedFromSettings,
                    this, [this](bool iconsMode) {
                setViewMode(iconsMode ? PandaFilePane::ViewMode::Icons
                                      : PandaFilePane::ViewMode::Details);
            });
            connect(m_settingsWin, &SettingsWindow::hiddenFilesChangedFromSettings,
                    this, [this](bool showHidden) {
                const auto base = QDir::AllEntries | QDir::NoDotAndDotDot;
                m_sharedModel->setFilter(showHidden ? (base | QDir::Hidden) : base);
            });
        }
        m_settingsWin->syncViewState(
            m_leftContainer->activePane()->viewMode() == PandaFilePane::ViewMode::Icons,
            (m_sharedModel->filter() & QDir::Hidden) != 0);
        if (showNow) {
            m_settingsWin->showWithAnimation();
        }
    }

    SettingsWindow* settingsWindow() const { return m_settingsWin; }

protected:
    void showEvent(QShowEvent* event) override
    {
        QMainWindow::showEvent(event);
        LiquidGlassManager::instance().applyToWindow(
            this, LiquidGlassManager::instance().isEnabled());
    }

    void paintEvent(QPaintEvent* event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        LiquidGlassManager::instance().paintGlassBackdrop(
            painter, rect(),
            LiquidGlassManager::instance().isDarkEffective(),
            LiquidGlassManager::instance().isEnabled(),
            0);
    }

    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (obj == m_searchBox && m_searchWidthAnim) {
            if (event->type() == QEvent::FocusIn) {
                const int dur = LiquidGlassManager::instance().effectiveAnimDuration(170);
                m_searchWidthAnim->stop();
                if (dur <= 0) {
                    m_searchBox->setMinimumWidth(300);
                } else {
                    m_searchWidthAnim->setDuration(dur);
                    m_searchWidthAnim->setStartValue(m_searchBox->minimumWidth());
                    m_searchWidthAnim->setEndValue(300);
                    m_searchWidthAnim->start();
                }
            } else if (event->type() == QEvent::FocusOut && m_searchBox->text().isEmpty()) {
                const int dur = LiquidGlassManager::instance().effectiveAnimDuration(170);
                m_searchWidthAnim->stop();
                if (dur <= 0) {
                    m_searchBox->setMinimumWidth(240);
                } else {
                    m_searchWidthAnim->setDuration(dur);
                    m_searchWidthAnim->setStartValue(m_searchBox->minimumWidth());
                    m_searchWidthAnim->setEndValue(240);
                    m_searchWidthAnim->start();
                }
            }
        } else if (m_bookmarkList && obj == m_bookmarkList->viewport()) {
            switch (event->type()) {
            case QEvent::DragEnter: {
                auto* e = static_cast<QDragEnterEvent*>(event);
                if (e->mimeData()->hasUrls()) {
                    e->setDropAction(e->modifiers() & Qt::ControlModifier
                                     ? Qt::CopyAction : Qt::MoveAction);
                    e->accept();
                } else {
                    e->ignore();
                }
                return true;
            }
            case QEvent::DragMove: {
                auto* e = static_cast<QDragMoveEvent*>(event);
                QListWidgetItem* item = m_bookmarkList->itemAt(e->position().toPoint());
                if (e->mimeData()->hasUrls() && item && (item->flags() & Qt::ItemIsSelectable) &&
                    !item->data(Qt::UserRole).toString().isEmpty()) {
                    e->setDropAction(e->modifiers() & Qt::ControlModifier
                                     ? Qt::CopyAction : Qt::MoveAction);
                    e->accept();
                } else {
                    e->ignore();
                }
                return true;
            }
            case QEvent::Drop: {
                auto* e = static_cast<QDropEvent*>(event);
                QListWidgetItem* item = m_bookmarkList->itemAt(e->position().toPoint());
                if (!e->mimeData()->hasUrls() || !item || !(item->flags() & Qt::ItemIsSelectable)) {
                    e->ignore();
                    return true;
                }
                const QString destDir = item->data(Qt::UserRole).toString();
                if (destDir.isEmpty()) {
                    e->ignore();
                    return true;
                }
                if (!QDir(destDir).exists()) {
                    QDir().mkpath(destDir);
                }
                const QString cloudId = item->data(Qt::UserRole + 4).toString();
                if (!cloudId.isEmpty()) {
                    for (const auto& svc : CloudServiceRegistry::instance().services()) {
                        if (svc.id == cloudId) {
                            AdaptiveCloudManager::instance().wakeService(svc.id, svc.endpoint, svc.token);
                            AdaptiveCloudManager::instance().touchService(svc.id);
                            break;
                        }
                    }
                }
                const bool copy = (e->modifiers() & Qt::ControlModifier) ||
                                  (e->dropAction() == Qt::CopyAction);
                for (const QUrl& url : e->mimeData()->urls()) {
                    if (!url.isLocalFile()) continue;
                    const QString src = url.toLocalFile();
                    const QString dst = uniqueDestinationPath(destDir, QFileInfo(src).fileName());
                    QString err;
                    const bool ok = QFileInfo(src).isDir()
                        ? (copy ? safeCopyDir(src, dst, &err) : safeMoveDir(src, dst, &err))
                        : (copy ? safeCopyFile(src, dst, true, &err) : safeMoveFile(src, dst, &err));
                    if (!ok) {
                        QMessageBox::warning(this, QStringLiteral("PandaManager"), err);
                    }
                }
                e->acceptProposedAction();
                return true;
            }
            default:
                break;
            }
        }
        return QMainWindow::eventFilter(obj, event);
    }

private slots:
    void syncMcpServer()
    {
        if (!m_ownsMcp || !m_mcpServer) return;
        const auto& lg = LiquidGlassManager::instance();
        m_mcpServer->setReadOnly(lg.mcpReadOnly());
        if (lg.mcpTcpEnabled()) {
            m_mcpServer->startTcp(lg.mcpPort());
        } else {
            m_mcpServer->stopTcp();
        }
    }

    void applyTheme()
    {
        const auto& lg = LiquidGlassManager::instance();
        const bool dark = lg.isDarkEffective();
        const bool glass = lg.isEnabled();

        lg.applyToWindow(this, glass);
        setStyleSheet(lg.buildStyleSheet(dark, glass));

        const QColor fg = dark ? QColor(232, 237, 245) : QColor(34, 40, 50);
        const QColor acc = lg.accentColor(dark);

        m_actCmdNew->setIcon(PandaManager::fluentIcon(QStringLiteral("new_folder"), acc, 17));
        m_actCmdCut->setIcon(PandaManager::fluentIcon(QStringLiteral("cut"), fg, 17));
        m_actCmdCopy->setIcon(PandaManager::fluentIcon(QStringLiteral("copy"), fg, 17));
        m_actCmdPaste->setIcon(PandaManager::fluentIcon(QStringLiteral("paste"), fg, 17));
        m_actCmdRename->setIcon(PandaManager::fluentIcon(QStringLiteral("rename"), fg, 17));
        m_actCmdDelete->setIcon(PandaManager::fluentIcon(QStringLiteral("delete"), fg, 17));
        m_actCmdDetails->setIcon(PandaManager::fluentIcon(QStringLiteral("details"), fg, 17));
        m_actCmdIcons->setIcon(PandaManager::fluentIcon(QStringLiteral("icons"), fg, 17));
        m_actSplitBtn->setIcon(PandaManager::fluentIcon(QStringLiteral("split"), fg, 17));
        m_actDetachBtn->setIcon(PandaManager::fluentIcon(QStringLiteral("detach"), fg, 17));
        m_actSettingsBtn->setIcon(PandaManager::fluentIcon(QStringLiteral("settings"), fg, 17));

        m_btnBack->setIcon(PandaManager::fluentIcon(QStringLiteral("back"), fg, 16));
        m_btnForward->setIcon(PandaManager::fluentIcon(QStringLiteral("forward"), fg, 16));
        m_btnUp->setIcon(PandaManager::fluentIcon(QStringLiteral("up"), fg, 16));
        m_btnRefresh->setIcon(PandaManager::fluentIcon(QStringLiteral("refresh"), fg, 16));

        m_btnAddCloudSidebar->setIcon(PandaManager::fluentIcon(QStringLiteral("plus"), acc, 15));

        m_leftContainer->updateIcons(fg);
        m_leftContainer->applyIconMetrics();
        if (m_rightContainer) {
            m_rightContainer->updateIcons(fg);
            m_rightContainer->applyIconMetrics();
        }
        m_studio->applyTheme();
        if (m_settingsWin) {
            m_settingsWin->applyTheme();
        }
        m_bookmarkList->viewport()->update();
        update();
    }

    void retranslateUi()
    {
        m_actCmdNew->setText(trKey("cmd.new"));
        m_actCmdCut->setText(trKey("cmd.cut"));
        m_actCmdCopy->setText(trKey("cmd.copy"));
        m_actCmdPaste->setText(trKey("cmd.paste"));
        m_actCmdRename->setText(trKey("cmd.rename"));
        m_actCmdDelete->setText(trKey("cmd.delete"));
        m_actCmdDetails->setText(trKey("cmd.view_details"));
        m_actCmdIcons->setText(trKey("cmd.view_icons"));
        m_actSplitBtn->setText(trKey("cmd.split"));
        m_actDetachBtn->setText(trKey("cmd.detach"));
        m_actDetachBtn->setToolTip(trKey("cmd.detach_tip"));
        m_actSettingsBtn->setText(trKey("settings.title"));
        m_actSettingsBtn->setToolTip(trKey("settings.open_tip"));

        m_btnBack->setToolTip(trKey("nav.back_tip"));
        m_btnForward->setToolTip(trKey("nav.forward_tip"));
        m_btnUp->setToolTip(trKey("nav.up_tip"));
        m_btnRefresh->setToolTip(trKey("nav.refresh_tip"));

        m_searchBox->setPlaceholderText(trKey("search.placeholder"));
        m_searchBox->setAccessibleName(trKey("search.accessible"));
        m_searchBox->setToolTip(trKey("search.tooltip"));
        m_btnDeepSearch->setText(trKey("search.deep_label"));
        m_btnDeepSearch->setToolTip(trKey("search.deep_tip"));

        m_btnAddCloudSidebar->setText(trKey("cloud.add_sidebar"));

        m_addressBar->retranslateUi();
        m_studio->retranslateUi();
        if (m_settingsWin) {
            m_settingsWin->retranslateUi();
        }

        m_sidebarDock->setWindowTitle(trKey("sidebar.title"));
        m_bookmarkList->setAccessibleName(trKey("sidebar.accessible"));
        rebuildSidebarItems();

        if (auto* pane = currentPane()) {
            setWindowTitle(QStringLiteral("PandaManager — %1").arg(pane->currentPath()));
            updateStatusBar();
        }
    }

    void rebuildSidebarItems()
    {
        m_bookmarkList->clear();
        auto addSection = [this](const QString& title) {
            auto* item = new QListWidgetItem(title, m_bookmarkList);
            item->setFlags(Qt::NoItemFlags);
        };
        auto addBookmark = [this](const QString& label, const char* iconName, const QString& path) {
            auto* item = new QListWidgetItem(label, m_bookmarkList);
            item->setData(Qt::UserRole, path);
            item->setData(Qt::UserRole + 2, QString::fromUtf8(iconName));
            item->setToolTip(path);
        };

        addSection(trKey("sidebar.quick_access"));
        addBookmark(trKey("sidebar.home"),      "home",      QStandardPaths::writableLocation(QStandardPaths::HomeLocation));
        addBookmark(trKey("sidebar.desktop"),   "desktop",   QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
        addBookmark(trKey("sidebar.downloads"), "downloads", QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));
        addBookmark(trKey("sidebar.documents"), "documents", QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));

        addSection(trKey("sidebar.this_pc"));
        addBookmark(trKey("sidebar.pictures"),  "pictures",  QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        addBookmark(trKey("sidebar.music"),     "music",     QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
        addBookmark(trKey("sidebar.videos"),    "videos",    QStandardPaths::writableLocation(QStandardPaths::MoviesLocation));
        addBookmark(trKey("sidebar.root"),      "disk",      QDir::rootPath());

        addSection(trKey("sidebar.cloud"));
        for (const auto& svc : CloudServiceRegistry::instance().services()) {
            auto* item = new QListWidgetItem(svc.label, m_bookmarkList);
            item->setData(Qt::UserRole, svc.mountPath);
            item->setData(Qt::UserRole + 2, QStringLiteral("cloud"));
            item->setData(Qt::UserRole + 3, AdaptiveCloudManager::instance().isServiceOnline(svc.id));
            item->setData(Qt::UserRole + 4, svc.id);
            item->setToolTip(svc.endpoint.isEmpty() ? svc.mountPath
                             : QStringLiteral("%1 (%2)").arg(svc.mountPath, svc.endpoint));
        }
    }

    void updateNavButtons()
    {
        auto* pane = currentPane();
        if (!pane) return;
        m_btnBack->setEnabled(pane->canGoBack());
        m_btnForward->setEnabled(pane->canGoForward());
    }

    void updateStatusBar()
    {
        auto* pane = currentPane();
        if (!pane) return;
        const int items = pane->itemCount();
        const int selected = pane->selectedCount();
        if (selected == 0) {
            m_statusLabel->setText(trKey("status.items").arg(items));
        } else if (selected == 1) {
            m_statusLabel->setText(trKey("status.items_one")
                .arg(items)
                .arg(formatByteSize(pane->selectedTotalBytes())));
        } else {
            m_statusLabel->setText(trKey("status.items_multi")
                .arg(items)
                .arg(selected)
                .arg(formatByteSize(pane->selectedTotalBytes())));
        }
    }

    void setViewMode(PandaFilePane::ViewMode mode)
    {
        m_leftContainer->setViewMode(mode);
        if (m_rightContainer) {
            m_rightContainer->setViewMode(mode);
        }
        const bool isDetails = (mode == PandaFilePane::ViewMode::Details);
        m_actCmdDetails->setChecked(isDetails);
        m_actCmdIcons->setChecked(!isDetails);
        if (m_settingsWin) {
            m_settingsWin->syncViewState(!isDetails, (m_sharedModel->filter() & QDir::Hidden) != 0);
        }
    }

    void toggleHiddenFiles()
    {
        const auto base = QDir::AllEntries | QDir::NoDotAndDotDot;
        const bool nowHidden = (m_sharedModel->filter() & QDir::Hidden) == 0;
        m_sharedModel->setFilter(nowHidden ? (base | QDir::Hidden) : base);
        if (m_settingsWin) {
            m_settingsWin->syncViewState(
                m_leftContainer->activePane()->viewMode() == PandaFilePane::ViewMode::Icons,
                nowHidden);
        }
    }

    void toggleSplitPane()
    {
        m_splitMode = !m_splitMode;
        m_actSplitBtn->setChecked(m_splitMode);

        if (m_splitMode && !m_rightContainer) {
            const QString startPath = m_leftContainer->activePane()
                ? m_leftContainer->activePane()->currentPath()
                : QDir::homePath();
            m_rightContainer = new PandaPaneContainer(m_sharedModel, startPath, m_splitter);
            m_rightContainer->setViewMode(m_leftContainer->activePane()->viewMode());
            m_rightContainer->updateIcons(
                LiquidGlassManager::instance().isDarkEffective()
                    ? QColor(232, 237, 245) : QColor(34, 40, 50));
            connectContainerSignals(m_rightContainer);
            m_splitter->addWidget(m_rightContainer);
        }

        if (!m_rightContainer) return;

        const int dur = LiquidGlassManager::instance().effectiveAnimDuration(200);
        const int halfW = qMax(260, m_splitter->width() / 2);
        if (dur <= 0) {
            m_rightContainer->setVisible(m_splitMode);
            if (m_splitMode) {
                m_splitter->setSizes({halfW, halfW});
            } else {
                m_activeContainer = m_leftContainer;
                syncActivePaneUI();
            }
            return;
        }

        if (!m_splitAnim) {
            m_splitAnim = new QVariantAnimation(this);
            m_splitAnim->setEasingCurve(QEasingCurve::OutQuart);
            connect(m_splitAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& val) {
                const int rightW = val.toInt();
                const int total = qMax(200, m_splitter->width());
                m_splitter->setSizes({qMax(120, total - rightW), rightW});
            });
            connect(m_splitAnim, &QVariantAnimation::finished, this, [this] {
                if (!m_splitMode && m_rightContainer) {
                    m_rightContainer->setVisible(false);
                    m_activeContainer = m_leftContainer;
                    syncActivePaneUI();
                }
            });
        }

        m_splitAnim->stop();
        m_splitAnim->setDuration(dur);
        if (m_splitMode) {
            m_rightContainer->setVisible(true);
            m_splitAnim->setStartValue(0);
            m_splitAnim->setEndValue(halfW);
        } else {
            const QList<int> cur = m_splitter->sizes();
            const int curRight = (cur.size() > 1 && cur[1] > 0) ? cur[1] : halfW;
            m_splitAnim->setStartValue(curRight);
            m_splitAnim->setEndValue(0);
        }
        m_splitAnim->start();
    }

    void detachToSeparateWindow()
    {
        QString targetPath = QDir::homePath();
        if (m_splitMode && m_rightContainer && m_rightContainer->activePane()) {
            targetPath = m_rightContainer->activePane()->currentPath();
            toggleSplitPane();
        } else if (m_activeContainer && m_activeContainer->tabCount() > 1 && m_activeContainer->activePane()) {
            targetPath = m_activeContainer->activePane()->currentPath();
            m_activeContainer->closeCurrentTab();
        } else if (currentPane()) {
            targetPath = currentPane()->currentPath();
        }

        auto* win = new PandaMainWindow(targetPath, m_mcpServer, nullptr);
        win->setAttribute(Qt::WA_DeleteOnClose, true);
        win->move(pos() + QPoint(44, 44));
        win->show();
    }

    void onFileActivated(const QString& path)
    {
        m_studio->openFile(path);
        if (m_shortcuts.contains(QStringLiteral("quicklook"))) {
            m_shortcuts.value(QStringLiteral("quicklook"))->setEnabled(false);
        }
        m_studio->showWithAnimation();
    }

    void triggerQuickLook()
    {
        auto* pane = currentPane();
        if (!pane) return;
        if (qobject_cast<QLineEdit*>(QApplication::focusWidget())) return;
        const QString path = pane->currentSelectedFilePath();
        if (!path.isEmpty() && QFileInfo(path).isFile()) {
            onFileActivated(path);
        }
    }

    void rebindShortcuts()
    {
        const auto& sm = ShortcutManager::instance();
        for (auto it = m_shortcuts.cbegin(); it != m_shortcuts.cend(); ++it) {
            it.value()->setKey(sm.sequence(it.key()));
        }
    }

private:
    PandaFilePane* currentPane() const
    {
        return m_activeContainer ? m_activeContainer->activePane() : nullptr;
    }

    void setupCommandBar()
    {
        m_commandBar = addToolBar(QStringLiteral("CommandBar"));
        m_commandBar->setObjectName(QStringLiteral("CommandBar"));
        m_commandBar->setMovable(false);
        m_commandBar->setFloatable(false);
        m_commandBar->setIconSize(QSize(17, 17));
        m_commandBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);

        m_actCmdNew = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->createNewFolder();
        });
        m_commandBar->addSeparator();

        m_actCmdCut = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->copySelectedToClipboard(true);
        });
        m_actCmdCopy = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->copySelectedToClipboard(false);
        });
        m_actCmdPaste = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->pasteFromClipboard();
        });
        m_actCmdRename = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->startRename();
        });
        m_actCmdDelete = m_commandBar->addAction(QString(), this, [this] {
            if (auto* p = currentPane()) p->deleteSelected();
        });

        auto* spacer = new QWidget(m_commandBar);
        spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        m_commandBar->addWidget(spacer);

        m_actCmdDetails = m_commandBar->addAction(QString());
        m_actCmdDetails->setCheckable(true);
        m_actCmdDetails->setChecked(true);
        connect(m_actCmdDetails, &QAction::triggered, this, [this] {
            setViewMode(PandaFilePane::ViewMode::Details);
        });

        m_actCmdIcons = m_commandBar->addAction(QString());
        m_actCmdIcons->setCheckable(true);
        connect(m_actCmdIcons, &QAction::triggered, this, [this] {
            setViewMode(PandaFilePane::ViewMode::Icons);
        });

        m_commandBar->addSeparator();

        m_actSplitBtn = m_commandBar->addAction(QString());
        m_actSplitBtn->setCheckable(true);
        connect(m_actSplitBtn, &QAction::triggered, this, &PandaMainWindow::toggleSplitPane);

        m_actDetachBtn = m_commandBar->addAction(QString(), this, &PandaMainWindow::detachToSeparateWindow);

        m_actSettingsBtn = m_commandBar->addAction(QString(), this, [this] {
            openSettingsWindow(true);
        });

        addToolBarBreak(Qt::TopToolBarArea);
    }

    void setupNavBar()
    {
        m_navBar = addToolBar(QStringLiteral("NavigationBar"));
        m_navBar->setObjectName(QStringLiteral("NavigationBar"));
        m_navBar->setMovable(false);
        m_navBar->setFloatable(false);

        auto* navHost = new QWidget(m_navBar);
        auto* lay = new QHBoxLayout(navHost);
        lay->setContentsMargins(0, 2, 0, 2);
        lay->setSpacing(6);

        auto makeNavBtn = [navHost]() {
            auto* b = new QToolButton(navHost);
            b->setFixedSize(32, 32);
            b->setIconSize(QSize(16, 16));
            b->setCursor(Qt::PointingHandCursor);
            return b;
        };

        m_btnBack = makeNavBtn();
        m_btnBack->setEnabled(false);
        connect(m_btnBack, &QToolButton::clicked, this, [this] {
            if (auto* p = currentPane()) p->goBack();
        });

        m_btnForward = makeNavBtn();
        m_btnForward->setEnabled(false);
        connect(m_btnForward, &QToolButton::clicked, this, [this] {
            if (auto* p = currentPane()) p->goForward();
        });

        m_btnUp = makeNavBtn();
        connect(m_btnUp, &QToolButton::clicked, this, [this] {
            if (auto* p = currentPane()) p->goUp();
        });

        m_btnRefresh = makeNavBtn();
        connect(m_btnRefresh, &QToolButton::clicked, this, [this] {
            if (auto* p = currentPane()) p->refresh();
        });

        m_addressBar = new AddressBar(navHost);
        m_addressBar->setPath(QDir::homePath());
        m_addressBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(m_addressBar, &AddressBar::pathEntered, this, [this](const QString& p) {
            if (auto* pane = currentPane()) pane->navigateTo(p);
        });
        connect(m_addressBar, &AddressBar::pathSegmentClicked, this, [this](const QString& p) {
            if (auto* pane = currentPane()) pane->navigateTo(p);
        });

        // Foto 3 fixed: balanced AddressBar (stretch 5) vs SearchBox (minWidth 240, stretch 2)
        m_searchBox = new QLineEdit(navHost);
        m_searchBox->setClearButtonEnabled(true);
        m_searchBox->setMinimumWidth(240);
        m_searchBox->setMaximumWidth(360);
        m_searchBox->setFixedHeight(34);
        m_searchBox->installEventFilter(this);

        m_searchWidthAnim = new QPropertyAnimation(m_searchBox, "minimumWidth", this);
        m_searchWidthAnim->setEasingCurve(QEasingCurve::OutCubic);

        m_btnDeepSearch = new QToolButton(navHost);
        m_btnDeepSearch->setCheckable(true);
        m_btnDeepSearch->setFixedHeight(34);
        m_btnDeepSearch->setCursor(Qt::PointingHandCursor);

        auto triggerFilter = [this] {
            const QString q = m_searchBox->text().trimmed();
            const bool deep = m_btnDeepSearch->isChecked();
            m_leftContainer->setFilter(q, deep);
            if (m_rightContainer) {
                m_rightContainer->setFilter(q, deep);
            }
        };

        auto* searchTimer = new QTimer(this);
        searchTimer->setSingleShot(true);
        searchTimer->setInterval(200);
        connect(m_searchBox, &QLineEdit::textChanged, searchTimer, [searchTimer] { searchTimer->start(); });
        connect(searchTimer, &QTimer::timeout, this, triggerFilter);
        connect(m_btnDeepSearch, &QToolButton::toggled, this, triggerFilter);

        lay->addWidget(m_btnBack);
        lay->addWidget(m_btnForward);
        lay->addWidget(m_btnUp);
        lay->addWidget(m_btnRefresh);
        lay->addSpacing(4);
        lay->addWidget(m_addressBar, 5);
        lay->addWidget(m_searchBox, 2);
        lay->addWidget(m_btnDeepSearch);

        m_navBar->addWidget(navHost);
    }

    void setupSidebar()
    {
        m_sidebarDock = new QDockWidget(this);
        m_sidebarDock->setObjectName(QStringLiteral("SidebarDock"));
        m_sidebarDock->setAllowedAreas(Qt::LeftDockWidgetArea);
        m_sidebarDock->setFeatures(QDockWidget::NoDockWidgetFeatures);
        m_sidebarDock->setTitleBarWidget(new QWidget(m_sidebarDock));
        m_sidebarDock->setMinimumWidth(210);
        m_sidebarDock->setMaximumWidth(265);

        // Dolphin-style isolated rounded frosted section card
        auto* wrapper = new QWidget(m_sidebarDock);
        auto* wrapLay = new QVBoxLayout(wrapper);
        wrapLay->setContentsMargins(10, 8, 6, 8);
        wrapLay->setSpacing(0);

        auto* card = new QFrame(wrapper);
        card->setObjectName(QStringLiteral("DolphinSectionCard"));
        auto* cardLay = new QVBoxLayout(card);
        cardLay->setContentsMargins(4, 6, 4, 8);
        cardLay->setSpacing(6);

        m_bookmarkList = new QListWidget(card);
        m_bookmarkList->setObjectName(QStringLiteral("SidebarList"));
        m_bookmarkList->setFrameShape(QFrame::NoFrame);
        m_bookmarkList->setMouseTracking(true);
        m_bookmarkList->setAcceptDrops(true);
        m_bookmarkList->viewport()->setAcceptDrops(true);
        m_bookmarkList->viewport()->installEventFilter(this);
        m_bookmarkList->setItemDelegate(new FluentSidebarDelegate(m_bookmarkList));

        auto navFromItem = [this](QListWidgetItem* item) {
            if (!item || !(item->flags() & Qt::ItemIsSelectable)) return;
            const QString cloudId = item->data(Qt::UserRole + 4).toString();
            if (!cloudId.isEmpty()) {
                for (const auto& svc : CloudServiceRegistry::instance().services()) {
                    if (svc.id == cloudId) {
                        AdaptiveCloudManager::instance().wakeService(svc.id, svc.endpoint, svc.token);
                        AdaptiveCloudManager::instance().touchService(svc.id);
                        break;
                    }
                }
            }
            const QString path = item->data(Qt::UserRole).toString();
            if (!path.isEmpty() && currentPane()) {
                if (!QDir(path).exists()) {
                    QDir().mkpath(path);
                }
                currentPane()->navigateTo(path);
            }
        };
        connect(m_bookmarkList, &QListWidget::itemClicked,   this, navFromItem);
        connect(m_bookmarkList, &QListWidget::itemActivated, this, navFromItem);

        // Foto 7: Add Cloud Service button directly under Cloud section
        m_btnAddCloudSidebar = new QPushButton(card);
        m_btnAddCloudSidebar->setCursor(Qt::PointingHandCursor);
        connect(m_btnAddCloudSidebar, &QPushButton::clicked, this, [this] {
            AddCloudServiceDialog dlg(this);
            dlg.exec();
        });

        cardLay->addWidget(m_bookmarkList, 1);
        cardLay->addWidget(m_btnAddCloudSidebar);
        wrapLay->addWidget(card);

        m_sidebarDock->setWidget(wrapper);
        addDockWidget(Qt::LeftDockWidgetArea, m_sidebarDock);
    }

    void setupCentralArea(const QString& initialPath)
    {
        auto* container = new QWidget(this);
        auto* lay = new QVBoxLayout(container);
        lay->setContentsMargins(2, 8, 10, 8);
        lay->setSpacing(0);

        m_splitter = new QSplitter(Qt::Horizontal, container);
        m_splitter->setHandleWidth(6);
        m_splitter->setChildrenCollapsible(false);

        const QString startDir = (!initialPath.isEmpty() && QDir(initialPath).exists())
            ? QDir::cleanPath(initialPath)
            : QDir::homePath();
        m_leftContainer = new PandaPaneContainer(m_sharedModel, startDir, m_splitter);
        m_activeContainer = m_leftContainer;
        connectContainerSignals(m_leftContainer);
        m_splitter->addWidget(m_leftContainer);

        lay->addWidget(m_splitter);
        setCentralWidget(container);
    }

    void connectContainerSignals(PandaPaneContainer* c)
    {
        connect(c, &PandaPaneContainer::paneFocused, this, [this, c] {
            if (m_activeContainer != c) {
                m_activeContainer = c;
                syncActivePaneUI();
            }
        });
        connect(c, &PandaPaneContainer::activeTabChanged, this, [this, c] {
            if (m_activeContainer == c) {
                syncActivePaneUI();
            }
        });
        connect(c, &PandaPaneContainer::statsChanged, this, [this, c] {
            if (m_activeContainer == c) {
                updateStatusBar();
            }
        });
        connect(c, &PandaPaneContainer::fileActivated, this, &PandaMainWindow::onFileActivated);
    }

    void syncActivePaneUI()
    {
        auto* pane = currentPane();
        if (!pane) return;
        const QString p = pane->currentPath();
        for (const auto& svc : CloudServiceRegistry::instance().services()) {
            if (!svc.mountPath.isEmpty() && p.startsWith(svc.mountPath)) {
                AdaptiveCloudManager::instance().touchService(svc.id);
            }
        }
        m_addressBar->setPath(p);
        setWindowTitle(QStringLiteral("PandaManager — %1").arg(p));
        updateNavButtons();
        updateStatusBar();
    }

    void setupStatusBar()
    {
        // Foto 6: Only item counts & selected count + size on bottom-left (no path!)
        m_statusLabel = new QLabel(this);
        m_progress = new QProgressBar(this);
        m_progress->setVisible(false);
        m_progress->setMaximumWidth(160);
        m_progress->setTextVisible(true);

        statusBar()->addWidget(m_statusLabel);
        statusBar()->addPermanentWidget(m_progress);
    }

    void setupGlobalShortcuts()
    {
        const auto& sm = ShortcutManager::instance();
        auto bind = [this, &sm](const QString& id, QWidget* scope, auto slot) {
            auto* sc = new QShortcut(sm.sequence(id), scope);
            if (scope != this) {
                sc->setContext(Qt::WidgetWithChildrenShortcut);
            }
            connect(sc, &QShortcut::activated, this, slot);
            m_shortcuts.insert(id, sc);
        };

        bind(QStringLiteral("split"), this, &PandaMainWindow::toggleSplitPane);
        bind(QStringLiteral("new_tab"), this, [this] {
            if (m_activeContainer && currentPane()) {
                m_activeContainer->addTab(currentPane()->currentPath());
            }
        });
        bind(QStringLiteral("close_tab"), this, [this] {
            if (m_activeContainer) m_activeContainer->closeCurrentTab();
        });
        bind(QStringLiteral("detach"), this, &PandaMainWindow::detachToSeparateWindow);
        bind(QStringLiteral("location"), this, [this] { m_addressBar->focusEdit(); });
        bind(QStringLiteral("search"), this, [this] {
            m_searchBox->setFocus();
            m_searchBox->selectAll();
        });
        bind(QStringLiteral("hidden"), this, &PandaMainWindow::toggleHiddenFiles);
        bind(QStringLiteral("new_folder"), this, [this] {
            if (auto* p = currentPane()) p->createNewFolder();
        });
        bind(QStringLiteral("rename"), m_splitter, [this] {
            if (auto* p = currentPane()) p->startRename();
        });
        bind(QStringLiteral("refresh"), this, [this] {
            if (auto* p = currentPane()) p->refresh();
        });
        bind(QStringLiteral("settings"), this, [this] { openSettingsWindow(true); });
        bind(QStringLiteral("back"), this, [this] {
            if (auto* p = currentPane()) p->goBack();
        });
        bind(QStringLiteral("forward"), this, [this] {
            if (auto* p = currentPane()) p->goForward();
        });
        bind(QStringLiteral("up"), this, [this] {
            if (auto* p = currentPane()) p->goUp();
        });
        bind(QStringLiteral("quicklook"), m_splitter, &PandaMainWindow::triggerQuickLook);
    }

    QFileSystemModel*   m_sharedModel        = nullptr;
    McpServer*          m_mcpServer          = nullptr;
    bool                m_ownsMcp            = false;
    SettingsWindow*     m_settingsWin        = nullptr;
    MediaStudioDialog*  m_studio             = nullptr;

    QToolBar*           m_commandBar         = nullptr;
    QToolBar*           m_navBar             = nullptr;
    AddressBar*         m_addressBar         = nullptr;
    QLineEdit*          m_searchBox          = nullptr;
    QToolButton*        m_btnDeepSearch      = nullptr;
    QPropertyAnimation* m_searchWidthAnim    = nullptr;
    QSplitter*          m_splitter           = nullptr;
    PandaPaneContainer* m_leftContainer      = nullptr;
    PandaPaneContainer* m_rightContainer     = nullptr;
    PandaPaneContainer* m_activeContainer    = nullptr;
    QVariantAnimation*  m_splitAnim          = nullptr;
    bool                m_splitMode          = false;

    QDockWidget*        m_sidebarDock        = nullptr;
    QListWidget*        m_bookmarkList       = nullptr;
    QPushButton*        m_btnAddCloudSidebar = nullptr;
    QLabel*             m_statusLabel        = nullptr;
    QProgressBar*       m_progress           = nullptr;

    QAction*            m_actCmdNew          = nullptr;
    QAction*            m_actCmdCut          = nullptr;
    QAction*            m_actCmdCopy         = nullptr;
    QAction*            m_actCmdPaste        = nullptr;
    QAction*            m_actCmdRename       = nullptr;
    QAction*            m_actCmdDelete       = nullptr;
    QAction*            m_actCmdDetails      = nullptr;
    QAction*            m_actCmdIcons        = nullptr;
    QAction*            m_actSplitBtn        = nullptr;
    QAction*            m_actDetachBtn       = nullptr;
    QAction*            m_actSettingsBtn     = nullptr;

    QToolButton*        m_btnBack            = nullptr;
    QToolButton*        m_btnForward         = nullptr;
    QToolButton*        m_btnUp              = nullptr;
    QToolButton*        m_btnRefresh         = nullptr;

    QMap<QString, QShortcut*> m_shortcuts;
};

#include "main.moc"

int main(int argc, char* argv[])
{
    // Headless AI MCP Server mode (stdio JSON-RPC 2.0)
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--mcp-server") == 0) {
            QCoreApplication coreApp(argc, argv);
            coreApp.setOrganizationName(QStringLiteral("CachyOS"));
            coreApp.setApplicationName(QStringLiteral("PandaManager"));
            coreApp.setApplicationVersion(QStringLiteral("1.0.0"));
            LiquidGlassManager::instance().init();
            McpServer server;
            server.setReadOnly(LiquidGlassManager::instance().mcpReadOnly());
            return server.runStdio();
        }
    }

    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("CachyOS"));
    app.setApplicationName(QStringLiteral("PandaManager"));
    app.setApplicationVersion(QStringLiteral("1.0.0"));

    TranslationManager::instance().init();
    LiquidGlassManager::instance().init();
    ShortcutManager::instance().init();
    CloudServiceRegistry::instance().init();
    AdaptiveCloudManager::instance().init();
    PandaManager::AuditLog::instance().open();

    const QStringList args = app.arguments();
    QString initialPath;
    const qsizetype pathIdx = args.indexOf(QStringLiteral("--path"));
    if (pathIdx >= 0 && pathIdx + 1 < args.size()) {
        initialPath = args.at(pathIdx + 1);
    }

    PandaMainWindow win(initialPath);

    const qsizetype ssIdx = args.indexOf(QStringLiteral("--screenshot"));
    const qsizetype ssSetIdx = args.indexOf(QStringLiteral("--screenshot-settings"));

    if (ssSetIdx >= 0 && ssSetIdx + 1 < args.size()) {
        win.show();
        win.openSettingsWindow(true);
        const QString outPath = args.at(ssSetIdx + 1);
        QTimer::singleShot(300, &win, [&win, &app, outPath] {
            if (auto* sw = win.settingsWindow()) {
                sw->grab().save(outPath);
            }
            app.quit();
        });
    } else {
        win.show();
        if (ssIdx >= 0 && ssIdx + 1 < args.size()) {
            const QString outPath = args.at(ssIdx + 1);
            QTimer::singleShot(300, &win, [&win, &app, outPath] {
                win.grab().save(outPath);
                app.quit();
            });
        }
    }

    return app.exec();
}
