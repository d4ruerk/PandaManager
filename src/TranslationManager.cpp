// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 PandaManager Contributors

#include "TranslationManager.hpp"

#include <QApplication>
#include <QHash>
#include <QLocale>
#include <QSettings>

namespace PandaManager {

namespace {

using LangMap = QHash<QString, QString>;
using DictMap = QHash<QString, LangMap>;

const DictMap& buildDictionary()
{
    static const DictMap dict = []() {
        DictMap d;

        auto add = [&](const char* key,
                       const char* it, const char* en, const char* ru,
                       const char* de, const char* fr, const char* es,
                       const char* ja, const char* ar, const char* hi,
                       const char* zh) {
            LangMap m;
            m.reserve(10);
            m.insert(QStringLiteral("it"), QString::fromUtf8(it));
            m.insert(QStringLiteral("en"), QString::fromUtf8(en));
            m.insert(QStringLiteral("ru"), QString::fromUtf8(ru));
            m.insert(QStringLiteral("de"), QString::fromUtf8(de));
            m.insert(QStringLiteral("fr"), QString::fromUtf8(fr));
            m.insert(QStringLiteral("es"), QString::fromUtf8(es));
            m.insert(QStringLiteral("ja"), QString::fromUtf8(ja));
            m.insert(QStringLiteral("ar"), QString::fromUtf8(ar));
            m.insert(QStringLiteral("hi"), QString::fromUtf8(hi));
            m.insert(QStringLiteral("zh"), QString::fromUtf8(zh));
            d.insert(QString::fromUtf8(key), std::move(m));
        };

        // Menus
        add("menu.file", "&File", "&File", "&Файл", "&Datei", "&Fichier", "&Archivo", "ファイル(&F)", "ملف(&F)", "फ़ाइल(&F)", "文件(&F)");
        add("menu.view", "&Visualizza", "&View", "&Вид", "&Ansicht", "&Affichage", "&Ver", "表示(&V)", "عرض(&V)", "दृश्य(&V)", "视图(&V)");
        add("menu.language", "&Lingua", "&Language", "&Язык", "&Sprache", "&Langue", "&Idioma", "言語(&L)", "اللغة(&L)", "भाषा(&L)", "语言(&L)");
        add("menu.help", "&?", "&Help", "&Справка", "&Hilfe", "&Aide", "&Ayuda", "ヘルプ(&H)", "مساعدة(&H)", "सहायता(&H)", "帮助(&H)");

        add("action.new_folder", "&Nuova cartella\tCtrl+Shift+N", "&New folder\tCtrl+Shift+N", "&Новая папка\tCtrl+Shift+N", "&Neuer Ordner\tCtrl+Shift+N", "&Nouveau dossier\tCtrl+Shift+N", "&Nueva carpeta\tCtrl+Shift+N", "新しいフォルダー(&N)\tCtrl+Shift+N", "مجلد جديد(&N)\tCtrl+Shift+N", "नया फ़ोल्डर(&N)\tCtrl+Shift+N", "新建文件夹(&N)\tCtrl+Shift+N");
        add("action.close", "&Chiudi", "&Close", "&Закрыть", "&Schließen", "&Fermer", "&Cerrar", "閉じる(&C)", "إغلاق(&C)", "बंद करें(&C)", "关闭(&C)");
        add("action.split_pane", "Doppio pannello (&F3)", "Split pane (&F3)", "Двойная панель (&F3)", "Geteilte Ansicht (&F3)", "Double panneau (&F3)", "Panel doble (&F3)", "分割ペイン (&F3)", "تقسيم اللوحة (&F3)", "विभाजित फलक (&F3)", "双窗格 (&F3)");
        add("action.show_hidden", "Mostra file nascosti\tCtrl+H", "Show hidden files\tCtrl+H", "Показать скрытые файлы\tCtrl+H", "Versteckte Dateien anzeigen\tCtrl+H", "Afficher les fichiers cachés\tCtrl+H", "Mostrar archivos ocultos\tCtrl+H", "隠しファイルを表示\tCtrl+H", "إظهار الملفات المخفية\tCtrl+H", "छिपी फ़ाइलें दिखाएं\tCtrl+H", "显示隐藏文件\tCtrl+H");
        add("action.liquid_glass", "Liquid Glass (sfocatura)", "Liquid Glass", "Liquid Glass (стекло)", "Liquid Glass", "Liquid Glass", "Liquid Glass", "Liquid Glass", "الزجاج السائل (Liquid Glass)", "लिक्विड ग्लास", "液态玻璃 (Liquid Glass)");
        add("action.lang_auto", "Automatica (Sistema)", "Auto (System)", "Авто (Система)", "Automatisch (System)", "Automatique (Système)", "Automático (Sistema)", "自動 (システム)", "تلقائي (النظام)", "स्वचालित (सिस्टम)", "自动 (系统)");
        add("action.kofi", "Supporta su Ko-fi", "Support on Ko-fi", "Поддержать на Ko-fi", "Auf Ko-fi unterstützen", "Soutenir sur Ko-fi", "Apoyar en Ko-fi", "Ko-fi で支援", "الدعم عبر Ko-fi", "Ko-fi पर सहायता करें", "在 Ko-fi 上支持");
        add("action.about", "Informazioni su PandaManager", "About PandaManager", "О программе PandaManager", "Über PandaManager", "À propos de PandaManager", "Acerca de PandaManager", "PandaManager について", "حول PandaManager", "PandaManager के बारे में", "关于 PandaManager");

        // Command Bar & Navigation Toolbar
        add("cmd.new", "Nuovo", "New", "Создать", "Neu", "Nouveau", "Nuevo", "新規", "جديد", "नया", "新建");
        add("cmd.cut", "Taglia", "Cut", "Вырезать", "Ausschneiden", "Couper", "Cortar", "切り取り", "قص", "कट", "剪切");
        add("cmd.copy", "Copia", "Copy", "Копировать", "Kopieren", "Copier", "Copiar", "コピー", "نسخ", "कॉपी", "复制");
        add("cmd.paste", "Incolla", "Paste", "Вставить", "Einfügen", "Coller", "Pegar", "貼り付け", "لصق", "पेस्ट", "粘贴");
        add("cmd.rename", "Rinomina", "Rename", "Переименовать", "Umbenennen", "Renommer", "Renombrar", "名前の変更", "إعادة تسمية", "नाम बदलें", "重命名");
        add("cmd.delete", "Elimina", "Delete", "Удалить", "Löschen", "Supprimer", "Eliminar", "削除", "حذف", "हटाएं", "删除");
        add("cmd.view_details", "Dettagli", "Details", "Таблица", "Details", "Détails", "Detalles", "詳細", "تفاصيل", "विवरण", "详细信息");
        add("cmd.view_icons", "Icone", "Icons", "Значки", "Symbole", "Icônes", "Iconos", "アイコン", "أيقونات", "आइकन", "图标");
        add("cmd.split", "Doppio pannello", "Split", "Две панели", "Teilen", "Diviser", "Dividir", "分割", "تقسيم", "विभाजित", "分栏");
        add("cmd.glass", "Glass", "Glass", "Стекло", "Glas", "Verre", "Cristal", "ガラス", "زجاج", "ग्लास", "玻璃");

        add("nav.back", "Indietro", "Back", "Назад", "Zurück", "Précédent", "Atrás", "戻る", "رجوع", "पीछे", "后退");
        add("nav.back_tip", "Indietro (Alt+←)", "Back (Alt+←)", "Назад (Alt+←)", "Zurück (Alt+←)", "Précédent (Alt+←)", "Atrás (Alt+←)", "戻る (Alt+←)", "رجوع (Alt+←)", "पीछे (Alt+←)", "后退 (Alt+←)");
        add("nav.forward", "Avanti", "Forward", "Вперёд", "Vorwärts", "Suivant", "Adelante", "進む", "أمام", "आगे", "前进");
        add("nav.forward_tip", "Avanti (Alt+→)", "Forward (Alt+→)", "Вперёд (Alt+→)", "Vorwärts (Alt+→)", "Suivant (Alt+→)", "Adelante (Alt+→)", "進む (Alt+→)", "أمام (Alt+→)", "आगे (Alt+→)", "前进 (Alt+→)");
        add("nav.up", "Su", "Up", "Вверх", "Hoch", "Dossier parent", "Subir", "上へ", "أعلى", "ऊपर", "向上");
        add("nav.up_tip", "Cartella superiore (Alt+↑)", "Up one level (Alt+↑)", "На уровень вверх (Alt+↑)", "Eine Ebene höher (Alt+↑)", "Dossier parent (Alt+↑)", "Subir un nivel (Alt+↑)", "上のフォルダーへ (Alt+↑)", "مستوى للأعلى (Alt+↑)", "एक स्तर ऊपर (Alt+↑)", "上一级 (Alt+↑)");
        add("nav.refresh", "Aggiorna", "Refresh", "Обновить", "Aktualisieren", "Actualiser", "Actualizar", "最新の情報に更新", "تحديث", "ताज़ा करें", "刷新");
        add("nav.refresh_tip", "Aggiorna (F5)", "Refresh (F5)", "Обновить (F5)", "Aktualisieren (F5)", "Actualiser (F5)", "Actualizar (F5)", "更新 (F5)", "تحديث (F5)", "ताज़ा करें (F5)", "刷新 (F5)");

        add("search.placeholder", "Cerca nella cartella…", "Search folder…", "Поиск в папке…", "Ordner durchsuchen…", "Rechercher…", "Buscar en carpeta…", "フォルダーを検索…", "البحث في المجلد…", "फ़ोल्डर में खोजें…", "搜索文件夹…");
        add("search.accessible", "Ricerca file", "File search", "Поиск файлов", "Dateisuche", "Recherche de fichiers", "Búsqueda de archivos", "ファイル検索", "بحث الملفات", "फ़ाइल खोज", "文件搜索");
        add("search.tooltip", "Filtra per nome (wildcards: *, ?)", "Filter by name (wildcards: *, ?)", "Фильтр по имени (*, ?)", "Nach Namen filtern (*, ?)", "Filtrer par nom (*, ?)", "Filtrar por nombre (*, ?)", "名前でフィルター (*, ?)", "تصفية بالاسم (*, ?)", "नाम से फ़िल्टर करें (*, ?)", "按名称过滤 (*, ?)");

        // Address bar
        add("addr.placeholder", "Digita un percorso e premi Invio…", "Type a path and press Enter…", "Введите путь и нажмите Enter…", "Pfad eingeben und Enter drücken…", "Saisissez un chemin et appuyez sur Entrée…", "Escribe una ruta y pulsa Enter…", "パスを入力して Enter を押す…", "اكتب مسارًا واضغط Enter…", "पथ लिखें और Enter दबाएं…", "输入路径并按 Enter…");
        add("addr.accessible", "Barra degli indirizzi", "Address bar", "Адресная строка", "Adressleiste", "Barre d'adresse", "Barra de direcciones", "アドレスバー", "شريط العناوين", "पता बार", "地址栏");
        add("addr.nav_to", "Vai a %1", "Navigate to %1", "Перейти к %1", "Navigieren zu %1", "Aller à %1", "Ir a %1", "%1 へ移動", "الانتقال إلى %1", "%1 पर जाएं", "转到 %1");

        // Sidebar
        add("sidebar.title", "Accesso rapido", "Navigation", "Навигация", "Navigation", "Navigation", "Navegación", "ナビゲーション", "التنقل", "नेविगेशन", "导航");
        add("sidebar.accessible", "Pannello di navigazione", "Navigation pane", "Панель навигации", "Navigationsbereich", "Volet de navigation", "Panel de navegación", "ナビゲーションウィンドウ", "لوحة التنقل", "नेविगेशन फलक", "导航窗格");
        add("sidebar.quick_access", "Accesso rapido", "Quick access", "Быстрый доступ", "Schnellzugriff", "Accès rapide", "Acceso rápido", "クイックアクセス", "الوصول السريع", "त्वरित पहुंच", "快速访问");
        add("sidebar.home", "Home", "Home", "Домашняя", "Persönlich", "Accueil", "Inicio", "ホーム", "الرئيسية", "होम", "主目录");
        add("sidebar.desktop", "Desktop", "Desktop", "Рабочий стол", "Desktop", "Bureau", "Escritorio", "デスクトップ", "سطح المكتب", "डेस्कटॉप", "桌面");
        add("sidebar.downloads", "Download", "Downloads", "Загрузки", "Downloads", "Téléchargements", "Descargas", "ダウンロード", "التنزيلات", "डाउनलोड", "下载");
        add("sidebar.documents", "Documenti", "Documents", "Документы", "Dokumente", "Documents", "Documentos", "ドキュメント", "المستندات", "दस्तावेज़", "文档");
        add("sidebar.this_pc", "Questo PC", "This PC", "Этот компьютер", "Dieser PC", "Ce PC", "Este equipo", "PC", "هذا الكمبيوتر", "यह पीसी", "此电脑");
        add("sidebar.pictures", "Immagini", "Pictures", "Изображения", "Bilder", "Images", "Imágenes", "ピクチャ", "الصور", "चित्र", "图片");
        add("sidebar.music", "Musica", "Music", "Музыка", "Musik", "Musique", "Música", "ミュージック", "الموسيقى", "संगीत", "音乐");
        add("sidebar.videos", "Video", "Videos", "Видео", "Videos", "Vidéos", "Vídeos", "ビデオ", "الفيديو", "वीडियो", "视频");
        add("sidebar.root", "Disco locale (/)", "Local Disk (/)", "Локальный диск (/)", "Lokaler Datenträger (/)", "Disque local (/)", "Disco local (/)", "ローカルディスク (/)", "القرص المحلي (/)", "स्थानीय डिस्क (/)", "本地磁盘 (/)");
        add("sidebar.cloud", "Cloud", "Cloud", "Облако", "Cloud", "Cloud", "Nube", "クラウド", "السحابة", "क्लाउड", "云端");
        add("sidebar.cloud_rclone", "Cloud Locale", "Local Cloud", "Локальное облако", "Lokale Cloud", "Cloud local", "Nube local", "ローカルクラウド", "سحابة محلية", "लोकल क्लाउड", "本地云端");

        // Context menu & dialogs
        add("ctx.open", "Apri", "Open", "Открыть", "Öffnen", "Ouvrir", "Abrir", "開く", "فتح", "खोलें", "打开");
        add("ctx.quicklook", "Anteprima rapida (Spazio)", "Quick Look (Space)", "Быстрый просмотр (Пробел)", "Schnellansicht (Leertaste)", "Aperçu rapide (Espace)", "Vista rápida (Espacio)", "クイックルック (Space)", "معاينة سريعة (مسافة)", "त्वरित झलक (Space)", "快速预览 (空格)");
        add("ctx.rename_key", "Rinomina (F2)", "Rename (F2)", "Переименовать (F2)", "Umbenennen (F2)", "Renommer (F2)", "Renombrar (F2)", "名前の変更 (F2)", "إعادة تسمية (F2)", "नाम बदलें (F2)", "重命名 (F2)");
        add("ctx.delete_key", "Elimina (Canc)", "Delete (Del)", "Удалить (Del)", "Löschen (Entf)", "Supprimer (Suppr)", "Eliminar (Supr)", "削除 (Del)", "حذف (Del)", "हटाएं (Del)", "删除 (Del)");
        add("ctx.new_folder", "Nuova cartella", "New folder", "Новая папка", "Neuer Ordner", "Nouveau dossier", "Nueva carpeta", "新しいフォルダー", "مجلد جديد", "नया फ़ोल्डर", "新建文件夹");

        add("dlg.delete_title", "Elimina", "Delete", "Удаление", "Löschen", "Supprimer", "Eliminar", "削除", "حذف", "हटाएं", "删除");
        add("dlg.delete_prompt", "Eliminare %1 elemento/i selezionato/i?", "Delete %1 selected item(s)?", "Удалить выбранные элементы (%1)?", "%1 ausgewählte(s) Element(e) löschen?", "Supprimer %1 élément(s) sélectionné(s) ?", "¿Eliminar %1 elemento(s) seleccionado(s)?", "選択した %1 個の項目を削除しますか？", "هل تريد حذف %1 عنصر محدد؟", "क्या %1 चयनित आइटम हटाएं?", "确定删除所选的 %1 个项目吗？");
        add("dlg.folder_name", "Nome cartella:", "Folder name:", "Имя папки:", "Ordnername:", "Nom du dossier :", "Nombre de la carpeta:", "フォルダー名:", "اسم المجلد:", "फ़ोल्डर का नाम:", "文件夹名称:");
        add("dlg.new_folder_default", "Nuova cartella", "New folder", "Новая папка", "Neuer Ordner", "Nouveau dossier", "Nueva carpeta", "新しいフォルダー", "مجلد جديد", "नया फ़ोल्डर", "新建文件夹");

        // QuickLook
        add("ql.title", "Anteprima rapida — QuickLook", "Quick Look", "Быстрый просмотр", "Schnellansicht", "Aperçu rapide", "Vista rápida", "クイックルック", "معاينة سريعة", "त्वरित झलक", "快速预览");
        add("ql.close", "Chiudi", "Close", "Закрыть", "Schließen", "Fermer", "Cerrar", "閉じる", "إغلاق", "बंद करें", "关闭");
        add("ql.play_pause_tip", "Riproduci / Pausa (P)", "Play / Pause (P)", "Воспроизвести / Пауза (P)", "Wiedergabe / Pause (P)", "Lecture / Pause (P)", "Reproducir / Pausa (P)", "再生 / 一時停止 (P)", "تشغيل / إيقاف مؤقت (P)", "चलाएं / रोकें (P)", "播放 / 暂停 (P)");
        add("ql.info_fmt", "%1  •  %2  •  Modificato: %3", "%1  •  %2  •  Modified: %3", "%1  •  %2  •  Изменено: %3", "%1  •  %2  •  Geändert: %3", "%1  •  %2  •  Modifié : %3", "%1  •  %2  •  Modificado: %3", "%1  •  %2  •  更新日時: %3", "%1  •  %2  •  تاريخ التعديل: %3", "%1  •  %2  •  संशोधित: %3", "%1  •  %2  •  修改时间: %3");
        add("ql.truncated", "\n\n— [Anteprima troncata a 32 KB] —", "\n\n— [Preview truncated at 32 KB] —", "\n\n— [Предпросмотр ограничен 32 КБ] —", "\n\n— [Vorschau bei 32 KB abgeschnitten] —", "\n\n— [Aperçu tronqué à 32 Ko] —", "\n\n— [Vista previa truncada a 32 KB] —", "\n\n— [プレビューは 32 KB で切り詰められました] —", "\n\n— [تم اقتطاع المعاينة عند 32 كيلوبايت] —", "\n\n— [पूर्वावलोकन 32 KB तक सीमित] —", "\n\n— [预览已截断为 32 KB] —");
        add("ql.no_preview", "Nessuna anteprima disponibile\n\n%1", "No preview available\n\n%1", "Предпросмотр недоступен\n\n%1", "Keine Vorschau verfügbar\n\n%1", "Aucun aperçu disponible\n\n%1", "Sin vista previa disponible\n\n%1", "プレビューはありません\n\n%1", "لا تتوفر معاينة\n\n%1", "कोई पूर्वावलोकन उपलब्ध नहीं\n\n%1", "无可用预览\n\n%1");

        // Status bar & About
        add("status.ready", "Pronto", "Ready", "Готово", "Bereit", "Prêt", "Listo", "準備完了", "جاهز", "तैयार", "就绪");
        add("status.items", "%1 elementi", "%1 items", "Элементов: %1", "%1 Elemente", "%1 éléments", "%1 elementos", "%1 個の項目", "%1 عناصر", "%1 आइटम", "%1 个项目");
        add("status.items_selected", "%1 elementi  |  %2 selezionati", "%1 items  |  %2 selected", "Элементов: %1  |  Выбрано: %2", "%1 Elemente  |  %2 ausgewählt", "%1 éléments  |  %2 sélectionné(s)", "%1 elementos  |  %2 seleccionado(s)", "%1 個の項目  |  %2 個選択", "%1 عناصر  |  %2 محدد", "%1 आइटम  |  %2 चयनित", "%1 个项目  |  已选择 %2 个");
        add("status.glass_on", "Liquid Glass attivo", "Liquid Glass: ON", "Liquid Glass: ВКЛ", "Liquid Glass: EIN", "Liquid Glass : ACTIVÉ", "Liquid Glass: SÍ", "Liquid Glass: オン", "الزجاج السائل: مفعّل", "लिक्विड ग्लास: चालू", "液态玻璃: 开启");
        add("status.glass_off", "Liquid Glass disattivo", "Liquid Glass: OFF", "Liquid Glass: ВЫКЛ", "Liquid Glass: AUS", "Liquid Glass : DÉSACTIVÉ", "Liquid Glass: NO", "Liquid Glass: オフ", "الزجاج السائل: متوقف", "लिक्विड ग्लास: बंद", "液态玻璃: 关闭");

        add("about.title", "Informazioni su PandaManager", "About PandaManager", "О программе PandaManager", "Über PandaManager", "À propos de PandaManager", "Acerca de PandaManager", "PandaManager について", "حول PandaManager", "PandaManager के बारे में", "关于 PandaManager");
        add("about.body",
            "<b>PandaManager v1.0.0</b><br>File manager minimal con Liquid Glass — stile Esplora File<br><br>Licenza: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Creato da <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>Minimal Liquid Glass file manager — Explorer style<br><br>License: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Created by <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>Минималистичный файловый менеджер с Liquid Glass<br><br>Лицензия: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Автор: <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>Minimalistischer Liquid-Glass-Dateimanager<br><br>Lizenz: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Erstellt von <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>Gestionnaire de fichiers minimal avec Liquid Glass<br><br>Licence : <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Créé par <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>Gestor de archivos minimalista con Liquid Glass<br><br>Licencia: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>Creado por <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>ミニマルな Liquid Glass ファイルマネージャー<br><br>ライセンス: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>作成: <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>مدير ملفات بسيط بتصميم Liquid Glass<br><br>الترخيص: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>تطوير: <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>लिक्विड ग्लास के साथ मिनिमल फ़ाइल प्रबंधक<br><br>लाइसेंस: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>निर्माता: <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>",
            "<b>PandaManager v1.0.0</b><br>极简液态玻璃文件管理器<br><br>许可证: <b>GNU GPL v3.0 (GPL-3.0-or-later)</b><br>作者: <b>d4ruerk</b><br><a href='https://github.com/d4ruerk/PandaManager'>GitHub</a>");

        // Settings Screen
        add("settings.title", "Impostazioni", "Settings", "Настройки", "Einstellungen", "Paramètres", "Configuración", "設定", "الإعدادات", "सेटिंग्स", "设置");
        add("settings.back", "Torna ai file", "Back to files", "Назад к файлам", "Zurück zu Dateien", "Retour aux fichiers", "Volver a archivos", "ファイルに戻る", "العودة إلى الملفات", "फ़ाइलों पर वापस जाएं", "返回文件");
        add("settings.open_tip", "Impostazioni (Ctrl+,)", "Settings (Ctrl+,)", "Настройки (Ctrl+,)", "Einstellungen (Ctrl+,)", "Paramètres (Ctrl+,)", "Configuración (Ctrl+,)", "設定 (Ctrl+,)", "الإعدادات (Ctrl+,)", "सेटिंग्स (Ctrl+,)", "设置 (Ctrl+,)");

        add("settings.section.appearance", "Aspetto & Liquid Glass", "Appearance & Liquid Glass", "Внешний вид и Liquid Glass", "Erscheinungsbild & Liquid Glass", "Apparence & Liquid Glass", "Apariencia y Liquid Glass", "外観と Liquid Glass", "المظهر و Liquid Glass", "दिखावट और लिक्विड ग्लास", "外观与液态玻璃");
        add("settings.section.explorer", "Esplora File & Comportamento", "Explorer & Behavior", "Проводник и поведение", "Explorer & Verhalten", "Explorateur & comportement", "Explorador y comportamiento", "エクスプローラーと動作", "المستكشف والسلوك", "एक्सप्लोरर और व्यवहार", "资源管理器与行为");
        add("settings.section.language", "Lingua dell'interfaccia", "Interface Language", "Язык интерфейса", "Oberflächensprache", "Langue de l'interface", "Idioma de la interfaz", "表示言語", "لغة الواجهة", "इंटरफ़ेस भाषा", "界面语言");
        add("settings.section.about", "Informazioni & Supporto", "About & Support", "О программе и поддержка", "Über & Unterstützung", "À propos & Soutien", "Acerca de y soporte", "情報とサポート", "حول والدعم", "परिचय और समर्थन", "关于与支持");

        add("settings.theme", "Tema", "Theme", "Тема", "Design", "Thème", "Tema", "テーマ", "السمة", "थीम", "主题");
        add("settings.theme.auto", "Automatico (Sistema)", "Auto (System)", "Авто (Система)", "Automatisch (System)", "Automatique (Système)", "Automático (Sistema)", "自動 (システム)", "تلقائي (النظام)", "स्वचालित (सिस्टम)", "自动 (系统)");
        add("settings.theme.dark", "Scuro", "Dark", "Тёмная", "Dunkel", "Sombre", "Oscuro", "ダーク", "داكن", "डार्क", "深色");
        add("settings.theme.light", "Chiaro", "Light", "Светлая", "Hell", "Clair", "Claro", "ライト", "فاتح", "लाइट", "浅色");

        add("settings.glass", "Effetto Liquid Glass (sfocatura e trasparenza)", "Liquid Glass effect (blur & translucency)", "Эффект Liquid Glass (размытие и прозрачность)", "Liquid Glass-Effekt (Unschärfe & Transparenz)", "Effet Liquid Glass (flou et transparence)", "Efecto Liquid Glass (desenfoque y transparencia)", "Liquid Glass 効果 (ぼかしと半透明)", "تأثير الزجاج السائل (التمويه والشفافية)", "लिक्विड ग्लास प्रभाव (धुंधला और पारदर्शी)", "液态玻璃效果 (模糊与半透明)");
        add("settings.glass_opacity", "Intensità vetro", "Glass opacity", "Плотность стекла", "Glasdeckkraft", "Opacité du verre", "Opacidad del cristal", "ガラスの不透明度", "كثافة الزجاج", "ग्लास अपारदर्शिता", "玻璃不透明度");
        add("settings.accent", "Colore di accento", "Accent color", "Акцентный цвет", "Akzentfarbe", "Couleur d'accentuation", "Color de énfasis", "アクセントカラー", "لون التمييز", "एक्सेंट रंग", "强调色");
        add("settings.animations", "Animazioni fluide dell'interfaccia", "Smooth UI animations", "Плавные анимации интерфейса", "Flüssige UI-Animationen", "Animations fluides de l'interface", "Animaciones fluidas de la interfaz", "滑らかな UI アニメーション", "رسوم متحركة سلسة للواجهة", "सुगम UI एनिमेशन", "流畅界面动画");
        add("settings.anim_speed", "Velocità animazioni", "Animation speed", "Скорость анимаций", "Animationsgeschwindigkeit", "Vitesse des animations", "Velocidad de animaciones", "アニメーション速度", "سرعة الرسوم المتحركة", "एनिमेशन गति", "动画速度");
        add("settings.anim.fast", "Rapida", "Fast", "Быстрая", "Schnell", "Rapide", "Rápida", "高速", "سريع", "तेज़", "快速");
        add("settings.anim.balanced", "Bilanciata", "Balanced", "Сбалансированная", "Ausgewogen", "Équilibrée", "Equilibrada", "標準", "متوازن", "संतुलित", "均衡");
        add("settings.anim.smooth", "Morbida", "Smooth", "Плавная", "Weich", "Douce", "Suave", "なめらか", "ناعم", "स्मूथ", "柔和");

        add("settings.default_view", "Modalità vista", "View mode", "Режим просмотра", "Ansichtsmodus", "Mode d'affichage", "Modo de vista", "表示モード", "وضع العرض", "दृश्य मोड", "视图模式");
        add("settings.show_hidden", "Mostra file e cartelle nascosti (Ctrl+H)", "Show hidden files and folders (Ctrl+H)", "Показывать скрытые файлы и папки (Ctrl+H)", "Versteckte Dateien und Ordner anzeigen (Ctrl+H)", "Afficher les fichiers et dossiers cachés (Ctrl+H)", "Mostrar archivos y carpetas ocultos (Ctrl+H)", "隠しファイル・フォルダーを表示 (Ctrl+H)", "إظهار الملفات والمجلدات المخفية (Ctrl+H)", "छिपी फ़ाइलें और फ़ोल्डर दिखाएं (Ctrl+H)", "显示隐藏文件和文件夹 (Ctrl+H)");
        add("settings.row_density", "Densità righe (vista Dettagli)", "Row density (Details view)", "Плотность строк (Таблица)", "Zeilendichte (Details)", "Densité des lignes (Détails)", "Densidad de filas (Detalles)", "行の密度 (詳細表示)", "كثافة الصفوف (التفاصيل)", "पंक्ति घनत्व (विवरण दृश्य)", "行密度 (详细信息视图)");
        add("settings.density.compact", "Compatta", "Compact", "Компактная", "Kompakt", "Compacte", "Compacta", "コンパクト", "مضغوط", "सघन", "紧凑");
        add("settings.density.comfortable", "Bilanciata", "Comfortable", "Обычная", "Standard", "Confortable", "Cómoda", "標準", "مريح", "आरामदायक", "适中");
        add("settings.density.spacious", "Ampia", "Spacious", "Просторная", "Geräumig", "Spacieuse", "Espaciosa", "広め", "واسع", "विस्तृत", "宽松");
        add("settings.icon_size", "Dimensione griglia icone", "Icon view size", "Размер значков", "Symbolgröße", "Taille des icônes", "Tamaño de iconos", "アイコンサイズ", "حجم الأيقونات", "आइकन आकार", "图标大小");
        add("settings.confirm_delete", "Chiedi conferma prima di eliminare", "Ask confirmation before deleting", "Запрашивать подтверждение перед удалением", "Vor dem Löschen bestätigen", "Demander confirmation avant de supprimer", "Pedir confirmación antes de eliminar", "削除前に確認する", "طلب التأكيد قبل الحذف", "हटाने से पहले पुष्टि मांगें", "删除前请求确认");
        add("settings.start_split", "Avvia sempre con doppio pannello (F3)", "Always start in split-pane mode (F3)", "Всегда запускать в двухпанельном режиме (F3)", "Immer im geteilten Modus starten (F3)", "Toujours démarrer en double panneau (F3)", "Iniciar siempre con panel doble (F3)", "常に分割ペインで起動 (F3)", "البدء دائمًا بوضع تقسيم اللوحة (F3)", "हमेशा विभाजित फलक में प्रारंभ करें (F3)", "始终以双窗格启动 (F3)");

        add("settings.language_label", "Lingua attiva", "Active language", "Текущий язык", "Aktive Sprache", "Langue active", "Idioma activo", "使用言語", "اللغة النشطة", "सक्रिय भाषा", "当前语言");
        add("settings.donate_kofi", "Supporta su Ko-fi", "Support on Ko-fi", "Поддержать на Ko-fi", "Auf Ko-fi unterstützen", "Soutenir sur Ko-fi", "Apoyar en Ko-fi", "Ko-fi で支援", "الدعم عبر Ko-fi", "Ko-fi पर सहायता करें", "在 Ko-fi 上支持");
        add("settings.open_github", "Progetto su GitHub", "GitHub Repository", "Репозиторий GitHub", "GitHub-Projekt", "Dépôt GitHub", "Repositorio en GitHub", "GitHub リポジトリ", "مستودع GitHub", "GitHub रिपॉजिटरी", "GitHub 仓库");
        add("settings.about_summary", "Versione 1.0.0  •  Licenza GNU GPL v3.0  •  Autore: d4ruerk", "Version 1.0.0  •  GNU GPL v3.0 License  •  Author: d4ruerk", "Версия 1.0.0  •  Лицензия GNU GPL v3.0  •  Автор: d4ruerk", "Version 1.0.0  •  GNU GPL v3.0 Lizenz  •  Autor: d4ruerk", "Version 1.0.0  •  Licence GNU GPL v3.0  •  Auteur : d4ruerk", "Versión 1.0.0  •  Licencia GNU GPL v3.0  •  Autor: d4ruerk", "バージョン 1.0.0  •  GNU GPL v3.0 ライセンス  •  作成: d4ruerk", "الإصدار 1.0.0  •  ترخيص GNU GPL v3.0  •  المطور: d4ruerk", "संस्करण 1.0.0  •  GNU GPL v3.0 लाइसेंस  •  निर्माता: d4ruerk", "版本 1.0.0  •  GNU GPL v3.0 许可证  •  作者: d4ruerk");

        // Status bar item counts (Foto 6)
        add("status.items_one", "%1 elementi (1 elemento - %2)", "%1 items (1 item - %2)", "Элементов: %1 (1 элемент - %2)", "%1 Elemente (1 Element - %2)", "%1 éléments (1 élément - %2)", "%1 elementos (1 elemento - %2)", "%1 個の項目 (1 項目 - %2)", "%1 عناصر (1 عنصر - %2)", "%1 आइटम (1 आइटम - %2)", "%1 个项目 (1 个项目 - %2)");
        add("status.items_multi", "%1 elementi (%2 selezionati - %3 totali)", "%1 items (%2 selected - %3 total)", "Элементов: %1 (выбрано %2 - всего %3)", "%1 Elemente (%2 ausgewählt - %3 gesamt)", "%1 éléments (%2 sélectionnés - %3 au total)", "%1 elementos (%2 seleccionados - %3 en total)", "%1 個の項目 (%2 選択 - 合計 %3)", "%1 عناصر (%2 محدد - الإجمالي %3)", "%1 आइटम (%2 चयनित - कुल %3)", "%1 个项目 (已选 %2 个 - 共 %3)");

        // Detach & Deep Search
        add("cmd.detach", "Stacca", "Detach", "Открепить", "Abdocken", "Détacher", "Desacoplar", "切り離す", "فصل", "अलग करें", "分离");
        add("cmd.detach_tip", "Apri il pannello o la scheda in una finestra separata (Ctrl+Shift+D)", "Open pane/tab in a separate desktop window (Ctrl+Shift+D)", "Открыть панель в отдельном окне (Ctrl+Shift+D)", "Bereich als eigenes Fenster öffnen (Ctrl+Shift+D)", "Ouvrir dans une fenêtre séparée (Ctrl+Shift+D)", "Abrir en ventana separada (Ctrl+Shift+D)", "別ウィンドウで開く (Ctrl+Shift+D)", "فتح في نافذة منفصلة (Ctrl+Shift+D)", "अलग विंडो में खोलें (Ctrl+Shift+D)", "在独立窗口中打开 (Ctrl+Shift+D)");
        add("search.deep_label", "Ricorsiva", "Deep", "Глубокий", "Tiefe", "Récursif", "Profunda", "再帰", "عميق", "गहन", "递归");
        add("search.deep_tip", "Ricerca veloce in RAM nelle sottocartelle (senza usura SSD)", "Fast RAM recursive subfolder search (zero SSD wear)", "Быстрый поиск в ОЗУ по подпапкам (без износа SSD)", "Schnelle RAM-Unterordnersuche (ohne SSD-Verschleiß)", "Recherche récursive rapide en RAM (sans usure SSD)", "Búsqueda recursiva rápida en RAM (sin desgaste SSD)", "高速 RAM サブフォルダー検索 (SSD負荷なし)", "بحث متكرر سريع في الذاكرة (دون إجهاد SSD)", "तेज़ RAM सबफ़ोल्डर खोज (शून्य SSD घिसाव)", "快速内存递归搜索 (零固态硬盘损耗)");

        // Media & File Studio
        add("studio.save", "Salva", "Save", "Сохранить", "Speichern", "Enregistrer", "Guardar", "保存", "حفظ", "सहेजें", "保存");
        add("studio.find_placeholder", "Trova nel testo…", "Find in text…", "Найти в тексте…", "Im Text suchen…", "Rechercher…", "Buscar en texto…", "テキスト検索…", "بحث في النص…", "पाठ में खोजें…", "在文本中查找…");
        add("studio.find_next", "Successivo", "Find next", "Далее", "Weitersuchen", "Suivant", "Siguiente", "次を検索", "التالي", "अगला खोजें", "查找下一个");
        add("studio.calc_sha256", "Calcola SHA-256", "Compute SHA-256", "Вычислить SHA-256", "SHA-256 berechnen", "Calculer SHA-256", "Calcular SHA-256", "SHA-256 を計算", "حساب SHA-256", "SHA-256 गणना करें", "计算 SHA-256");

        // Settings extra sections
        add("settings.section.shortcuts", "Scorciatoie da tastiera", "Keyboard Shortcuts", "Горячие клавиши", "Tastenkürzel", "Raccourcis clavier", "Atajos de teclado", "キーボードショートカット", "اختصارات لوحة المفاتيح", "कीबोर्ड शॉर्टकट", "键盘快捷键");
        add("settings.section.cloud", "Cloud & Servizi remoti", "Cloud & Remote Services", "Облако и сервисы", "Cloud & Dienste", "Cloud et services", "Nube y servicios", "クラウドとサービス", "السحابة والخدمات", "क्लाउड और सेवाएं", "云服务");
        add("settings.section.mcp", "Server AI (MCP)", "AI Server (MCP)", "AI-сервер (MCP)", "KI-Server (MCP)", "Serveur IA (MCP)", "Servidor IA (MCP)", "AI サーバー (MCP)", "خادم الذكاء الاصطناعي (MCP)", "AI सर्वर (MCP)", "AI 服务器 (MCP)");
        add("settings.reset_shortcuts", "Ripristina predefiniti", "Reset defaults", "Сбросить", "Zurücksetzen", "Réinitialiser", "Restablecer", "既定に戻す", "إعادة تعيين", "डिफ़ॉल्ट रीसेट करें", "恢复默认");

        // Cloud Add dialog (Foto 7)
        add("cloud.add_sidebar", "Aggiungi servizio Cloud", "Add Cloud Service", "Добавить облако", "Cloud hinzufügen", "Ajouter un cloud", "Añadir servicio", "クラウドを追加", "إضافة خدمة سحابية", "क्लाउड सेवा जोड़ें", "添加云服务");
        add("cloud.add_btn", "Aggiungi servizio", "Add service", "Добавить сервис", "Dienst hinzufügen", "Ajouter", "Añadir servicio", "サービスを追加", "إضافة خدمة", "सेवा जोड़ें", "添加服务");
        add("cloud.add_title", "Collega servizio Cloud / Remoto", "Connect Cloud / Remote Service", "Подключить облачный сервис", "Cloud- / Remote-Dienst verbinden", "Connecter un service cloud", "Conectar servicio en la nube", "クラウド / リモート接続", "ربط خدمة سحابية", "क्लाउड / रिमोट सेवा जोड़ें", "连接云端 / 远程服务");
        add("cloud.provider", "Provider", "Provider", "Провайдер", "Anbieter", "Fournisseur", "Proveedor", "プロバイダー", "المزود", "प्रदाता", "服务商");
        add("cloud.name", "Nome visualizzato", "Display name", "Отображаемое имя", "Anzeigename", "Nom affiché", "Nombre", "表示名", "اسم العرض", "प्रदर्शित नाम", "显示名称");
        add("cloud.mount_path", "Cartella locale / sync", "Local folder / sync", "Локальная папка / синхр.", "Lokaler Ordner / Sync", "Dossier local / sync", "Carpeta local / sync", "ローカルフォルダー", "المجلد المحلي", "स्थानीय फ़ोल्डर", "本地文件夹 / 同步目录");
        add("cloud.endpoint", "Endpoint WebDAV / HTTPS", "WebDAV / HTTPS Endpoint", "WebDAV / HTTPS эндпоинт", "WebDAV- / HTTPS-Endpunkt", "Point de terminaison WebDAV / HTTPS", "Endpoint WebDAV / HTTPS", "WebDAV / HTTPS エンドポイント", "نقطة نهاية WebDAV / HTTPS", "WebDAV / HTTPS एंडपॉइंट", "WebDAV / HTTPS 地址");
        add("cloud.token", "Token Bearer (opz.)", "Bearer Token (opt.)", "Bearer-токен (необяз.)", "Bearer-Token (opt.)", "Jeton Bearer (opt.)", "Token Bearer (opc.)", "Bearer トークン (任意)", "رمز Bearer (اختياري)", "Bearer टोकन (वैकल्पिक)", "Bearer 令牌 (可选)");
        add("cloud.adaptive_title", "Timer cloud adattivo (base 15 min)", "Adaptive cloud timer (15 min base)", "Адаптивный таймер облака (база 15 мин)", "Adaptiver Cloud-Timer (Basis 15 Min.)", "Minuteur cloud adaptatif (base 15 min)", "Temporizador cloud adaptativo (base 15 min)", "適応型クラウドタイマー (基本15分)", "مؤقت السحابة التكيفي (الأساس 15 دقيقة)", "अनुकूली क्लाउड टाइमर (आधार 15 मिनट)", "自适应云休眠定时器 (默认 15 分钟)");
        add("cloud.adaptive_sub", "Zero consumo a riposo; sveglia su richiesta e adatta i 15 min dopo 7 giorni d'uso", "Zero idle usage; wakes on demand and adapts the 15 min timeout after 7 days of use", "Нулевой расход в покое; пробуждается по запросу и адаптируется после 7 дней", "Null Leerlaufverbrauch; wacht bei Bedarf auf und passt 15 Min. nach 7 Tagen an", "Consommation nulle au repos ; réveil à la demande et adaptation après 7 jours", "Consumo nulo en reposo; despierta bajo demanda y se adapta tras 7 días", "待機時消費ゼロ・オンデマンド起動・7日間使用後にタイムアウトを自動最適化", "استهلاك صفري في الخمول؛ يستيقظ عند الطلب ويتكيف بعد 7 أيام", "निष्क्रिय में शून्य खपत; मांग पर जागेगा और 7 दिनों बाद अनुकूलित होगा", "闲置零功耗；按需唤醒，使用满 7 天后自动按服务习惯动态调整休眠时长");
        add("cloud.action_label", "Connessione / Nuovo", "Connection / New", "Подключение / Новый", "Verbindung / Neu", "Connexion / Nouveau", "Conexión / Nuevo", "接続 / 新規", "اتصال / جديد", "कनेक्शन / नया", "连接 / 新建");
        add("cloud.toggle_conn", "Connetti / Disconnetti", "Connect / Disconnect", "Подкл. / Откл.", "Verbinden / Trennen", "Connecter / Déconnecter", "Conectar / Desconectar", "接続 / 切断", "اتصال / فصل", "कनेक्ट / डिस्कनेक्ट", "连接 / 断开");
        add("cloud.state_online", "Attivo • timeout %1 min", "Online • timeout %1 min", "Активен • таймаут %1 мин", "Aktiv • Timeout %1 Min.", "En ligne • délai %1 min", "En línea • tiempo %1 min", "オンライン • %1分後休止", "متصل • مهلة %1 دقيقة", "ऑनलाइन • टाइमआउट %1 मि.", "在线 • %1 分钟后休眠");
        add("cloud.state_dormant", "Riposo • 0% risorse", "Dormant • 0% resources", "Сон • 0% ресурсов", "Ruhend • 0% Ressourcen", "En veille • 0% ressources", "En reposo • 0% recursos", "休止中 • リソース0%", "خامل • 0% موارد", "निष्क्रिय • 0% संसाधन", "休眠中 • 0% 资源占用");
        add("cloud.learning_days", "Apprendimento (%1g/7g)", "Learning (%1d left / 7d)", "Обучение (ост. %1 дн. из 7)", "Lernphase (noch %1T / 7T)", "Apprentissage (%1j rest. / 7j)", "Aprendiendo (faltan %1d / 7d)", "学習中 (あと%1日 / 7日)", "تعلّم (متبقي %1 يوم / 7)", "सीख रहा (%1 दिन शेष / 7)", "学习期 (距7天还剩 %1 天)");
        add("cloud.adaptive_active", "Adattivo attivo (%1 min)", "Adaptive active (%1 min)", "Адаптивный (%1 мин)", "Adaptiv aktiv (%1 Min.)", "Adaptatif actif (%1 min)", "Adaptativo activo (%1 min)", "自動最適化有効 (%1分)", "التكيفي نشط (%1 دقيقة)", "अनुकूली सक्रिय (%1 मि.)", "自适应已启用 (%1 分钟)");
        add("cloud.hint", "Connessione nativa Qt6 HTTPS/WebDAV zero-dipendenze (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud, NAS) con risparmio energetico adattivo.", "Native zero-dependency Qt6 HTTPS/WebDAV connection (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud, NAS) with adaptive sleep.", "Нативное подключение Qt6 HTTPS/WebDAV (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) с адаптивным сном.", "Native Qt6-HTTPS/WebDAV-Verbindung ohne Drittabhängigkeiten (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) mit adaptivem Ruhemodus.", "Connexion native Qt6 HTTPS/WebDAV sans dépendance (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) avec mise en veille adaptative.", "Conexión nativa Qt6 HTTPS/WebDAV sin dependencias (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) con reposo adaptativo.", "外部依存なしのネイティブ Qt6 HTTPS/WebDAV 接続 (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) と適応型スリープ対応。", "اتصال Qt6 HTTPS/WebDAV أصلي بدون تبعيات خارجية مع وضع سكون تكيفي ذكي.", "शून्य-निर्भरता नेटिव Qt6 HTTPS/WebDAV कनेक्शन (Google Drive, MEGA, Proton Drive, OneDrive, Nextcloud) अनुकूली स्लीप के साथ।", "原生零外部依赖 Qt6 HTTPS/WebDAV 连接（Google Drive、MEGA、Proton Drive、OneDrive、Nextcloud、NAS），支持自适应休眠。");
        add("cloud.confirm_add", "Aggiungi", "Add", "Добавить", "Hinzufügen", "Ajouter", "Añadir", "追加", "إضافة", "जोड़ें", "添加");

        // MCP
        add("mcp.enable_tcp", "Abilita server MCP locale TCP (127.0.0.1:47291) mentre l'app è aperta", "Enable local TCP MCP server (127.0.0.1:47291) while app is running", "Включить локальный TCP MCP-сервер (127.0.0.1:47291)", "Lokalen TCP-MCP-Server aktivieren (127.0.0.1:47291)", "Activer le serveur MCP TCP local (127.0.0.1:47291)", "Activar servidor MCP TCP local (127.0.0.1:47291)", "ローカル TCP MCP サーバーを有効化 (127.0.0.1:47291)", "تمكين خادم MCP المحلي عبر TCP (127.0.0.1:47291)", "स्थानीय TCP MCP सर्वर सक्षम करें (127.0.0.1:47291)", "启用本地 TCP MCP 服务器 (127.0.0.1:47291)");
        add("mcp.read_only", "Modalità sola lettura (blocca scritture/rinomine da AI per sicurezza)", "Read-Only safety mode (blocks AI file writes/renames)", "Только чтение (безопасный режим для ИИ)", "Nur-Lesen-Modus (blockiert KI-Schreibzugriffe)", "Mode lecture seule (bloque les écritures IA)", "Modo solo lectura (bloquea escrituras de IA)", "読み取り専用セーフティモード (AI書き込み禁止)", "وضع القراءة فقط (حماية من التعديل)", "केवल-पढ़ने के लिए सुरक्षा मोड", "只读安全模式 (禁止 AI 写入或重命名)");
        add("mcp.status_on", "Stato TCP: ATTIVO su 127.0.0.1:%1  •  Stdio disponibile con --mcp-server", "TCP Status: ACTIVE on 127.0.0.1:%1  •  Stdio available via --mcp-server", "Статус TCP: АКТИВЕН 127.0.0.1:%1  •  Stdio: --mcp-server", "TCP-Status: AKTIV auf 127.0.0.1:%1  •  Stdio: --mcp-server", "Statut TCP : ACTIF sur 127.0.0.1:%1  •  Stdio : --mcp-server", "Estado TCP: ACTIVO en 127.0.0.1:%1  •  Stdio: --mcp-server", "TCP状態: 有効 127.0.0.1:%1  •  Stdio: --mcp-server", "حالة TCP: نشط على 127.0.0.1:%1  •  Stdio: --mcp-server", "TCP स्थिति: 127.0.0.1:%1 पर सक्रिय  •  Stdio: --mcp-server", "TCP 状态: 运行于 127.0.0.1:%1  •  支持 --mcp-server");
        add("mcp.status_off", "Stato TCP: SPENTO  •  Client AI stdio pronti tramite --mcp-server", "TCP Status: OFF  •  Stdio AI clients ready via --mcp-server", "Статус TCP: ВЫКЛ  •  Stdio готов через --mcp-server", "TCP-Status: AUS  •  Stdio bereit über --mcp-server", "Statut TCP : DÉSACTIVÉ  •  Stdio prêt via --mcp-server", "Estado TCP: APAGADO  •  Stdio listo vía --mcp-server", "TCP状態: 停止  •  --mcp-server で Stdio 利用可能", "حالة TCP: متوقف  •  Stdio جاهز عبر --mcp-server", "TCP स्थिति: बंद  •  --mcp-server द्वारा Stdio तैयार", "TCP 状态: 关闭  •  可通过 --mcp-server 使用 Stdio");
        add("mcp.copy_json", "Copia configurazione JSON MCP", "Copy MCP JSON config", "Копировать JSON MCP", "MCP-JSON kopieren", "Copier JSON MCP", "Copiar JSON MCP", "MCP JSON をコピー", "نسخ إعداد JSON لـ MCP", "MCP JSON कॉपी करें", "复制 MCP JSON 配置");

        // Configurable shortcut labels (Dolphin parity)
        add("sc.split", "Dividi pannello", "Split view", "Разделить панель", "Ansicht teilen", "Diviser la vue", "Dividir vista", "ビューを分割", "تقسيم العرض", "दृश्य विभाजित करें", "拆分视图");
        add("sc.new_tab", "Nuova scheda", "New tab", "Новая вкладка", "Neuer Tab", "Nouvel onglet", "Nueva pestaña", "新しいタブ", "علامة تبويب جديدة", "नया टैब", "新建标签页");
        add("sc.close_tab", "Chiudi scheda", "Close tab", "Закрыть вкладку", "Tab schließen", "Fermer l'onglet", "Cerrar pestaña", "タブを閉じる", "إغلاق علامة التبويب", "टैब बंद करें", "关闭标签页");
        add("sc.detach", "Stacca in nuova finestra", "Detach to new window", "Открепить в окно", "In Fenster abdocken", "Détacher en fenêtre", "Desacoplar en ventana", "別ウィンドウへ切り離し", "فصل إلى نافذة", "नई विंडो में अलग करें", "分离到新窗口");
        add("sc.location", "Modifica indirizzo", "Edit location", "Изменить адрес", "Adresse bearbeiten", "Modifier l'adresse", "Editar ubicación", "場所を編集", "تعديل المسار", "स्थान संपादित करें", "编辑地址");
        add("sc.search", "Cerca file", "Find / Search", "Поиск", "Suchen", "Rechercher", "Buscar", "検索", "بحث", "खोजें", "搜索");
        add("sc.hidden", "Mostra file nascosti", "Show hidden files", "Скрытые файлы", "Versteckte Dateien", "Fichiers cachés", "Archivos ocultos", "隠しファイル", "الملفات المخفية", "छिपी फ़ाइलें", "显示隐藏文件");
        add("sc.new_folder", "Nuova cartella", "Create folder", "Новая папка", "Neuer Ordner", "Nouveau dossier", "Nueva carpeta", "新規フォルダー", "مجلد جديد", "नया फ़ोल्डर", "新建文件夹");
        add("sc.rename", "Rinomina", "Rename", "Переименовать", "Umbenennen", "Renommer", "Renombrar", "名前の変更", "إعادة تسمية", "नाम बदलें", "重命名");
        add("sc.refresh", "Aggiorna", "Reload", "Обновить", "Neu laden", "Actualiser", "Actualizar", "再読み込み", "تحديث", "रीलोड करें", "刷新");
        add("sc.quicklook", "Apri Media & File Studio", "Open Media & File Studio", "Открыть студию файлов", "Medien- & Dateistudio", "Ouvrir le studio", "Abrir estudio", "スタジオを開く", "فتح الاستوديو", "स्टूडियो खोलें", "打开媒体文件工作室");
        add("sc.settings", "Impostazioni", "Configure PandaManager", "Настройки", "Einstellungen", "Paramètres", "Configuración", "設定", "الإعدادات", "सेटिंग्स", "设置");
        add("sc.back", "Indietro", "Back", "Назад", "Zurück", "Précédent", "Atrás", "戻る", "رجوع", "पीछे", "后退");
        add("sc.forward", "Avanti", "Forward", "Вперёд", "Vorwärts", "Suivant", "Adelante", "進む", "أمام", "आगे", "前进");
        add("sc.up", "Cartella superiore", "Up", "Вверх", "Hoch", "Parent", "Subir", "上へ", "أعلى", "ऊपर", "向上");

        return d;
    }();
    return dict;
}

} // namespace

TranslationManager& TranslationManager::instance()
{
    static TranslationManager inst;
    return inst;
}

TranslationManager::TranslationManager(QObject* parent)
    : QObject(parent)
{
}

const QVector<LanguageInfo>& TranslationManager::supportedLanguages()
{
    static const QVector<LanguageInfo> langs = {
        {QStringLiteral("it"), QStringLiteral("Italiano")},
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("ru"), QStringLiteral("Русский")},
        {QStringLiteral("de"), QStringLiteral("Deutsch")},
        {QStringLiteral("fr"), QStringLiteral("Français")},
        {QStringLiteral("es"), QStringLiteral("Español")},
        {QStringLiteral("ja"), QStringLiteral("日本語")},
        {QStringLiteral("ar"), QStringLiteral("العربية")},
        {QStringLiteral("hi"), QStringLiteral("हिन्दी")},
        {QStringLiteral("zh"), QStringLiteral("中文 (简体)")},
    };
    return langs;
}

QString TranslationManager::detectSystemLanguage()
{
    const QStringList uiLangs = QLocale::system().uiLanguages();
    const auto& supported = supportedLanguages();
    for (const QString& raw : uiLangs) {
        const QString normalized = raw.toLower();
        QString prefix = normalized;
        const qsizetype dash = normalized.indexOf(QLatin1Char('-'));
        const qsizetype under = normalized.indexOf(QLatin1Char('_'));
        qsizetype sep = -1;
        if (dash >= 0 && under >= 0) {
            sep = qMin(dash, under);
        } else {
            sep = qMax(dash, under);
        }
        if (sep > 0) {
            prefix = normalized.left(sep);
        }
        for (const auto& info : supported) {
            if (info.code == prefix) {
                return info.code;
            }
        }
    }
    return QStringLiteral("en");
}

QString TranslationManager::resolveLanguage(const QString& code) const
{
    if (code.isEmpty() || code == QLatin1String("auto")) {
        return detectSystemLanguage();
    }
    for (const auto& info : supportedLanguages()) {
        if (info.code == code) {
            return code;
        }
    }
    return detectSystemLanguage();
}

void TranslationManager::init()
{
    QSettings settings;
    const QString saved = settings.value(QStringLiteral("ui/language"), QStringLiteral("auto")).toString();
    m_configuredLang = saved;
    m_effectiveLang = resolveLanguage(saved);
    applyLayoutDirection();
}

void TranslationManager::setLanguage(const QString& code)
{
    const QString normalized = code.isEmpty() ? QStringLiteral("auto") : code;
    QSettings settings;
    settings.setValue(QStringLiteral("ui/language"), normalized);

    m_configuredLang = normalized;
    const QString nextEffective = resolveLanguage(normalized);
    const bool changed = (nextEffective != m_effectiveLang);
    m_effectiveLang = nextEffective;
    applyLayoutDirection();

    if (changed) {
        emit languageChanged(m_effectiveLang);
    } else {
        // Still notify listeners so menu check state or dynamic strings stay consistent
        emit languageChanged(m_effectiveLang);
    }
}

QString TranslationManager::configuredLanguage() const
{
    return m_configuredLang;
}

QString TranslationManager::effectiveLanguage() const
{
    return m_effectiveLang;
}

bool TranslationManager::isRtl() const
{
    return m_effectiveLang == QLatin1String("ar");
}

void TranslationManager::applyLayoutDirection() const
{
    if (qApp) {
        qApp->setLayoutDirection(isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    }
}

QString TranslationManager::trKey(const QString& key) const
{
    const auto& dict = buildDictionary();
    const auto it = dict.constFind(key);
    if (it == dict.constEnd()) {
        return key;
    }
    const auto langIt = it->constFind(m_effectiveLang);
    if (langIt != it->constEnd() && !langIt->isEmpty()) {
        return *langIt;
    }
    const auto enIt = it->constFind(QStringLiteral("en"));
    if (enIt != it->constEnd()) {
        return *enIt;
    }
    return key;
}

} // namespace PandaManager
