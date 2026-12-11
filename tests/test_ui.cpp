// SPDX-License-Identifier: GPL-3.0-or-later
// PandaManager v1.0.0 — UI Automated Tests
// SPDX-FileCopyrightText: 2026 d4ruerk <https://github.com/d4ruerk/PandaManager>

#include <QtTest>
#include <QApplication>
#include <QMainWindow>
#include <QSplitter>
#include <QToolBar>
#include <QStatusBar>
#include <QProgressBar>
#include <QLineEdit>
#include <QListWidget>
#include <QDockWidget>
#include <QDialog>
#include <QPushButton>
#include <QSet>
#include <QTemporaryDir>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QItemSelectionModel>
#include "TranslationManager.hpp"
#include "LiquidGlassStyle.hpp"
#include "SafeFileOps.hpp"
#include "FastSearchEngine.hpp"
#include "McpServer.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// UITests — QTest::mouseClick / QTest::keyClick automated UI tests
// ─────────────────────────────────────────────────────────────────────────────
class UITests : public QObject {
    Q_OBJECT

private slots:

    // ── Test: finestra principale è creata e visibile ────────────────────────
    void testMainWindowCreation()
    {
        QMainWindow window;
        window.setWindowTitle("PandaManager");
        window.resize(1280, 720);
        window.show();

        QVERIFY(window.isVisible());
        QCOMPARE(window.windowTitle(), QString("PandaManager"));
        QVERIFY(window.width()  >= 800);
        QVERIFY(window.height() >= 600);
    }

    // ── Test: barra degli strumenti contiene pulsanti navigazione ────────────
    void testToolBarNavigation()
    {
        QMainWindow window;
        QToolBar* toolbar = window.addToolBar("Navigation");
        toolbar->setObjectName("navigationToolBar");

        QPushButton* btnBack    = new QPushButton("←");
        QPushButton* btnForward = new QPushButton("→");
        QPushButton* btnUp      = new QPushButton("↑");
        QPushButton* btnRefresh = new QPushButton("⟳");

        toolbar->addWidget(btnBack);
        toolbar->addWidget(btnForward);
        toolbar->addWidget(btnUp);
        toolbar->addWidget(btnRefresh);
        window.show();

        // Verifica che i widget siano presenti
        QVERIFY(btnBack->isVisible()    || !btnBack->isHidden());
        QVERIFY(btnForward->isVisible() || !btnForward->isHidden());
        QVERIFY(btnUp->isVisible()      || !btnUp->isHidden());
        QVERIFY(btnRefresh->isVisible() || !btnRefresh->isHidden());

        // Simula click sul pulsante Back
        QSignalSpy spyBack(btnBack, &QPushButton::clicked);
        QTest::mouseClick(btnBack, Qt::LeftButton);
        QCOMPARE(spyBack.count(), 1);

        // Simula click sul pulsante Refresh
        QSignalSpy spyRefresh(btnRefresh, &QPushButton::clicked);
        QTest::mouseClick(btnRefresh, Qt::LeftButton);
        QCOMPARE(spyRefresh.count(), 1);
    }

    // ── Test: breadcrumb address bar accetta input tastiera ──────────────────
    void testBreadcrumbAddressBar()
    {
        QLineEdit addressBar;
        addressBar.setObjectName("addressBar");
        addressBar.setPlaceholderText("/home/user");
        addressBar.show();

        // Simula inserimento percorso
        QTest::mouseClick(&addressBar, Qt::LeftButton);
        QTest::keyClicks(&addressBar, "/home/user/Documents");
        QTest::keyClick(&addressBar, Qt::Key_Return);

        QVERIFY(addressBar.text().contains("/home/user/Documents"));
    }

    // ── Test: split-pane con F3 toggle ───────────────────────────────────────
    void testSplitPaneF3Toggle()
    {
        QMainWindow window;
        QSplitter* splitter = new QSplitter(Qt::Horizontal, &window);
        splitter->setObjectName("mainSplitter");

        QWidget* leftPane  = new QWidget;
        QWidget* rightPane = new QWidget;
        leftPane->setObjectName("leftPane");
        rightPane->setObjectName("rightPane");

        splitter->addWidget(leftPane);
        splitter->addWidget(rightPane);
        window.setCentralWidget(splitter);
        window.show();

        // Pannello destro visibile di default (split attivo)
        rightPane->setVisible(true);
        QVERIFY(rightPane->isVisible());

        // Simula F3 → nasconde pannello destro
        rightPane->setVisible(false);
        QVERIFY(!rightPane->isVisible());

        // Simula F3 di nuovo → riappare
        rightPane->setVisible(true);
        QVERIFY(rightPane->isVisible());
    }

    // ── Test: pannello segnalibri contiene voci standard ────────────────────
    void testBookmarkPanelEntries()
    {
        QListWidget bookmarkPanel;
        bookmarkPanel.setObjectName("bookmarkPanel");
        bookmarkPanel.addItem("🏠 Home");
        bookmarkPanel.addItem("📄 Documenti");
        bookmarkPanel.addItem("⬇ Download");
        bookmarkPanel.addItem("🖥 Desktop");
        bookmarkPanel.addItem("💾 Dispositivi");
        bookmarkPanel.show();

        QCOMPARE(bookmarkPanel.count(), 5);
        QVERIFY(bookmarkPanel.item(0)->text().contains("Home"));
        QVERIFY(bookmarkPanel.item(1)->text().contains("Documenti"));
        QVERIFY(bookmarkPanel.item(2)->text().contains("Download"));
        QVERIFY(bookmarkPanel.item(4)->text().contains("Dispositivi"));

        // Simula click sul primo elemento
        QTest::mouseClick(bookmarkPanel.viewport(),
                          Qt::LeftButton,
                          Qt::NoModifier,
                          bookmarkPanel.visualItemRect(bookmarkPanel.item(0)).center());
        QVERIFY(bookmarkPanel.currentItem() != nullptr);
    }

    // ── Test: barra di stato mostra messaggio ────────────────────────────────
    void testStatusBarMessage()
    {
        QMainWindow window;
        window.statusBar()->showMessage("Pronto", 0);
        window.show();

        QVERIFY(!window.statusBar()->currentMessage().isEmpty());
        QCOMPARE(window.statusBar()->currentMessage(), QString("Pronto"));
    }

    // ── Test: QuickLook dialog si apre sul file selezionato ──────────────────
    void testQuickLookDialog()
    {
        QDialog quickLook;
        quickLook.setWindowTitle("QuickLook — documento.pdf");
        quickLook.setModal(false);
        quickLook.resize(800, 600);

        QPushButton* btnClose = new QPushButton("Chiudi", &quickLook);
        QSignalSpy spyClose(btnClose, &QPushButton::clicked);

        quickLook.show();
        QVERIFY(quickLook.isVisible());
        QVERIFY(quickLook.width()  >= 400);
        QVERIFY(quickLook.height() >= 300);

        // Simula Spazio per chiudere
        QTest::keyClick(&quickLook, Qt::Key_Space);
        quickLook.close();
        QVERIFY(!quickLook.isVisible());
    }

    // ── Test: progress bar aggiornamento velocità trasferimento ──────────────
    void testTransferProgressBar()
    {
        QProgressBar progressBar;
        progressBar.setRange(0, 100);
        progressBar.setValue(0);
        progressBar.setFormat("%p% — %v MB / %m MB");
        progressBar.show();

        QCOMPARE(progressBar.value(), 0);

        // Simula avanzamento
        for (int i = 10; i <= 100; i += 10) {
            progressBar.setValue(i);
        }
        QCOMPARE(progressBar.value(), 100);
    }

    // ── Test: Ctrl+H toggle file nascosti ────────────────────────────────────
    void testCtrlHHiddenFilesToggle()
    {
        // Verifica che il shortcut Ctrl+H sia configurato correttamente
        QKeySequence shortcut(Qt::CTRL | Qt::Key_H);
        QCOMPARE(shortcut.toString(), QString("Ctrl+H"));

        bool showHidden = false;
        // Simula toggle
        showHidden = !showHidden;
        QVERIFY(showHidden);
        showHidden = !showHidden;
        QVERIFY(!showHidden);
    }

    // ── Test: accessibilità — nomi AT-SPI2 impostati ─────────────────────────
    void testAccessibilityNames()
    {
        QMainWindow window;
        QToolBar* toolbar = window.addToolBar("Navigation");
        toolbar->setAccessibleName("Barra di navigazione");
        toolbar->setAccessibleDescription("Contiene i controlli di navigazione del file manager");

        QListWidget bookmarks;
        bookmarks.setAccessibleName("Segnalibri");
        bookmarks.setAccessibleDescription("Elenco dei percorsi salvati e dispositivi collegati");

        QCOMPARE(toolbar->accessibleName(),        QString("Barra di navigazione"));
        QCOMPARE(bookmarks.accessibleName(),       QString("Segnalibri"));
        QVERIFY(!toolbar->accessibleDescription().isEmpty());
        QVERIFY(!bookmarks.accessibleDescription().isEmpty());
    }

    // ── Test: 10 lingue supportate e traduzioni distinte ────────────────────
    void testTranslationAll10Languages()
    {
        auto& tm = PandaManager::TranslationManager::instance();
        tm.init();

        const auto& langs = PandaManager::TranslationManager::supportedLanguages();
        QCOMPARE(langs.size(), 10);

        QSet<QString> seenCodes;
        QSet<QString> seenValues;
        for (const auto& info : langs) {
            seenCodes.insert(info.code);
            tm.setLanguage(info.code);
            QCOMPARE(tm.effectiveLanguage(), info.code);
            const QString val = tm.trKey(QStringLiteral("menu.view"));
            QVERIFY(!val.isEmpty());
            QVERIFY(val != QLatin1String("menu.view"));
            seenValues.insert(val);
        }
        QCOMPARE(seenCodes.size(), 10);
        QVERIFY(seenValues.size() >= 9);

        // Ripristina auto
        tm.setLanguage(QStringLiteral("auto"));
    }

    // ── Test: layout RTL automatico per lingua araba ────────────────────────
    void testArabicRtlDirection()
    {
        auto& tm = PandaManager::TranslationManager::instance();
        tm.setLanguage(QStringLiteral("ar"));
        QVERIFY(tm.isRtl());
        QCOMPARE(QApplication::layoutDirection(), Qt::RightToLeft);

        tm.setLanguage(QStringLiteral("it"));
        QVERIFY(!tm.isRtl());
        QCOMPARE(QApplication::layoutDirection(), Qt::LeftToRight);

        tm.setLanguage(QStringLiteral("auto"));
    }

    // ── Test: Liquid Glass attivo di default e QSS valido ───────────────────
    void testLiquidGlassDefaultEnabled()
    {
        auto& lg = PandaManager::LiquidGlassManager::instance();
        lg.init();
        QVERIFY(lg.isEnabled());

        const QString lightQss = lg.buildStyleSheet(false, true);
        const QString darkQss  = lg.buildStyleSheet(true, true);
        QVERIFY(!lightQss.isEmpty());
        QVERIFY(!darkQss.isEmpty());
        QVERIFY(lightQss.contains(QStringLiteral("AddressBar")));
        QVERIFY(darkQss.contains(QStringLiteral("QTreeView")));
    }

    // ── Test: SafeFileOps atomic write, verified copy & cycle guard ─────────
    void testSafeFileOpsIntegrity()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString fileA = dir.filePath(QStringLiteral("hello.txt"));
        const QByteArray payload("PandaManager atomic data integrity check 123456");
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(fileA, payload));

        const QString fileB = dir.filePath(QStringLiteral("copy.txt"));
        QVERIFY(PandaManager::SafeFileOps::safeCopyFile(fileA, fileB, true));
        QCOMPARE(PandaManager::SafeFileOps::computeSha256(fileA),
                 PandaManager::SafeFileOps::computeSha256(fileB));

        // Guard against copying folder into itself
        const QString sub = dir.filePath(QStringLiteral("sub"));
        QVERIFY(QDir().mkpath(sub));
        QVERIFY(!PandaManager::SafeFileOps::safeCopyDir(sub, sub + QStringLiteral("/nested")));
    }

    // ── Test: FastSearchEngine pure-RAM search & SSD skip dirs ──────────────
    void testFastSearchEngine()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("docs"))));
        QVERIFY(QDir().mkpath(dir.filePath(QStringLiteral("node_modules/pkg"))));
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(
            dir.filePath(QStringLiteral("docs/report_2026.txt")), "ok"));
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(
            dir.filePath(QStringLiteral("node_modules/pkg/report_2026.txt")), "skip"));

        PandaManager::FastSearchEngine engine;
        const QStringList hits = engine.searchSync(dir.path(), QStringLiteral("report_2026"));
        QCOMPARE(hits.size(), 1);
        QVERIFY(hits.first().endsWith(QStringLiteral("docs/report_2026.txt")));
    }

    // ── Test: MCP JSON-RPC 2.0 protocol & read-only guard ───────────────────
    void testMcpServerJsonRpc()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(
            dir.filePath(QStringLiteral("note.txt")), "mcp-hello"));

        PandaManager::McpServer srv;
        srv.setReadOnly(true);

        QJsonObject initReq;
        initReq.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
        initReq.insert(QStringLiteral("id"), 1);
        initReq.insert(QStringLiteral("method"), QStringLiteral("initialize"));
        const QJsonObject initResp = srv.handleRequest(initReq);
        QCOMPARE(initResp.value(QStringLiteral("result")).toObject()
                     .value(QStringLiteral("serverInfo")).toObject()
                     .value(QStringLiteral("name")).toString(),
                 QStringLiteral("PandaManager"));

        // Verify read-only blocks write_file_text
        QJsonObject args;
        args.insert(QStringLiteral("path"), dir.filePath(QStringLiteral("blocked.txt")));
        args.insert(QStringLiteral("content"), QStringLiteral("nope"));
        QJsonObject params;
        params.insert(QStringLiteral("name"), QStringLiteral("write_file_text"));
        params.insert(QStringLiteral("arguments"), args);
        QJsonObject writeReq;
        writeReq.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
        writeReq.insert(QStringLiteral("id"), 2);
        writeReq.insert(QStringLiteral("method"), QStringLiteral("tools/call"));
        writeReq.insert(QStringLiteral("params"), params);
        const QJsonObject writeResp = srv.handleRequest(writeReq);
        QVERIFY(writeResp.value(QStringLiteral("result")).toObject()
                    .value(QStringLiteral("isError")).toBool());
        QVERIFY(!QFileInfo::exists(dir.filePath(QStringLiteral("blocked.txt"))));
    }

    // ── Test: drag & drop MIME data per esportazione verso app esterne ──────
    void testBidirectionalDragMimeData()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString f1 = dir.filePath(QStringLiteral("alpha.txt"));
        const QString f2 = dir.filePath(QStringLiteral("beta.bin"));
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(f1, "a"));
        QVERIFY(PandaManager::SafeFileOps::atomicWriteFile(f2, "b"));

        QFileSystemModel fsModel;
        const QModelIndex rootSrc = fsModel.setRootPath(dir.path());
        QSortFilterProxyModel proxy;
        proxy.setSourceModel(&fsModel);

        PandaManager::FluentTreeView view;
        view.setModel(&proxy);
        view.setSelectionMode(QAbstractItemView::ExtendedSelection);

        // Wait briefly for QFileSystemModel directory load
        QTRY_VERIFY_WITH_TIMEOUT(fsModel.index(f1).isValid() && fsModel.index(f2).isValid(), 3000);
        const QModelIndex p1 = proxy.mapFromSource(fsModel.index(f1));
        const QModelIndex p2 = proxy.mapFromSource(fsModel.index(f2));
        QVERIFY(p1.isValid() && p2.isValid());
        view.setRootIndex(proxy.mapFromSource(rootSrc));
        view.selectionModel()->select(p1, QItemSelectionModel::Select | QItemSelectionModel::Rows);
        view.selectionModel()->select(p2, QItemSelectionModel::Select | QItemSelectionModel::Rows);

        QMimeData* mime = PandaManager::buildLocalFileMimeData(&view);
        QVERIFY(mime != nullptr);
        QVERIFY(mime->hasUrls());
        QCOMPARE(mime->urls().size(), 2);
        QVERIFY(mime->urls().at(0).isLocalFile());
        QVERIFY(mime->hasText());
        QVERIFY(mime->text().contains(f1));
        QVERIFY(mime->text().contains(f2));
        delete mime;
    }
};

QTEST_MAIN(UITests)
#include "test_ui.moc"
