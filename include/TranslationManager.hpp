// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 PandaManager Contributors

#pragma once

#include <QObject>
#include <QString>
#include <QVector>

namespace PandaManager {

struct LanguageInfo {
    QString code;
    QString nativeName;
};

class TranslationManager : public QObject {
    Q_OBJECT
public:
    static TranslationManager& instance();

    void init();
    void setLanguage(const QString& code);

    QString configuredLanguage() const; // "auto" or language code
    QString effectiveLanguage() const;  // resolved code: it, en, ru, de, fr, es, ja, ar, hi, zh
    bool isRtl() const;

    QString trKey(const QString& key) const;

    static const QVector<LanguageInfo>& supportedLanguages();
    static QString detectSystemLanguage();

signals:
    void languageChanged(const QString& effectiveCode);

private:
    explicit TranslationManager(QObject* parent = nullptr);
    ~TranslationManager() override = default;

    TranslationManager(const TranslationManager&) = delete;
    TranslationManager& operator=(const TranslationManager&) = delete;

    QString resolveLanguage(const QString& code) const;
    void applyLayoutDirection() const;

    QString m_configuredLang = QStringLiteral("auto");
    QString m_effectiveLang  = QStringLiteral("en");
};

inline QString trKey(const char* key)
{
    return TranslationManager::instance().trKey(QString::fromUtf8(key));
}

inline QString trKey(const QString& key)
{
    return TranslationManager::instance().trKey(key);
}

} // namespace PandaManager
