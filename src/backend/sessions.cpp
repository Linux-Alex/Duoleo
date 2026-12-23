#include "backend/controller.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

namespace dupleo {

QVariantList Controller::savedSessions(bool hideCompleted) const
{
    QVariantList list;
    for (const auto &path : Session::available()) {
        QFile file(QDir(path).filePath("session.json"));
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject data = QJsonDocument::fromJson(file.readAll()).object();
        const bool completed = data.value("completed").toBool();
        if (hideCompleted && completed)
            continue;
        const bool current = m_session && path == m_session->directory;
        QString title = data.value("title").toString(tr("Untitled"));
        if (current)
            title = tr("%1 (current)").arg(title);
        list.append(QVariantMap{{"path", path},
                                {"title", title},
                                {"completed", completed},
                                {"current", current},
                                {"modified", QLocale().toString(QFileInfo(file).lastModified(), QLocale::ShortFormat)}});
    }
    return list;
}

void Controller::restoreSession(const QString &path)
{
    if (m_busy || path.isEmpty())
        return;
    if (m_session && path == m_session->directory)
        return;
    QString error;
    auto restored = Session::open(path, &error);
    if (!restored) {
        message(error, true);
        return;
    }
    m_session = std::move(restored);
    m_calibrating = m_session->calibration;
    m_mockSheets = 5;
    m_undo.clear();
    m_redo.clear();
    m_lastExport.clear();
    resetVariants();
    syncModel(0);
    refresh();
    message(tr("Restored %1.").arg(m_session->title));
}

void Controller::deleteSession(const QString &path)
{
    if (m_busy || path.isEmpty())
        return;
    const bool current = m_session && path == m_session->directory;
    QString error;
    auto stored = current ? nullptr : Session::open(path, &error);
    Session *entry = current ? m_session.get() : stored.get();
    if (!entry || !entry->remove()) {
        message(error.isEmpty() ? tr("Could not delete the session.") : error, true);
        return;
    }
    if (current) {
        m_session.reset();
        m_undo.clear();
        m_redo.clear();
        m_lastExport.clear();
        resetVariants();
        syncModel();
        refresh();
    }
    message(tr("Session deleted."));
}

QVariant Controller::setting(const QString &key, const QVariant &fallback) const
{
    return QSettings().value(key, fallback);
}

void Controller::setSetting(const QString &key, const QVariant &value)
{
    QSettings().setValue(key, value);
    if (key.startsWith("email/") || key.startsWith("blank/")) {
        refreshVariantDetails();
        emit variantChanged();
    }
    if (key == "sessions/cleanupDays")
        Session::cleanCompleted(value.toInt());
    emit changed();
}

void Controller::setLanguage(const QString &code)
{
    if (code == m_language)
        return;
    m_language = code;
    QSettings().setValue("ui/language", code);
    applyLanguage();
    emit languageChanged();
}

void Controller::applyLanguage()
{
    if (m_translator) {
        QCoreApplication::removeTranslator(m_translator);
        m_translator->deleteLater();
        m_translator = nullptr;
    }
    const QLocale locale = m_language == "system" ? QLocale() : QLocale(m_language);
    const QString application = QCoreApplication::applicationDirPath();
    const QStringList directories{
        QDir::cleanPath(application + QStringLiteral("/../share/dupleo/translations")),
#ifdef DUPLEO_TRANSLATIONS
        QStringLiteral(DUPLEO_TRANSLATIONS),
#else
        QDir::cleanPath(application + QStringLiteral("/../share/dupleo/translations")),
#endif
        application,
        QDir::cleanPath(application + QStringLiteral("/translations")),
    };
    for (const QString &directory : directories) {
        auto *translator = new QTranslator(this);
        if (translator->load(locale, QStringLiteral("dupleo"), QStringLiteral("_"), directory)) {
            m_translator = translator;
            break;
        }
        delete translator;
    }
    if (m_translator)
        QCoreApplication::installTranslator(m_translator);
    reloadTranslations();
}

void Controller::reloadTranslations()
{
    const int page = m_currentPage;
    resetVariants();
    syncModel(page);
    refresh();
}
}
