#include "backend/scannersetup.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QtConcurrentRun>

namespace dupleo {

namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("ScannerSetup", text);
}

QString modeLabel(const QString &name)
{
    if (name == "Color")
        return tr("Colour");
    if (name == "Gray")
        return tr("Grayscale");
    if (name == "Lineart")
        return tr("Black and white");
    return name;
}
}

ScanOptions loadScanOptions()
{
    return ScanOptions::fromJson(QJsonObject::fromVariantMap(QSettings().value("scanner/options").toMap()));
}

void storeScanOptions(const ScanOptions &options)
{
    QSettings settings;
    settings.setValue("scanner/options", options.json().toVariantMap());
}

ScannerSetup::ScannerSetup(QObject *parent)
    : QObject(parent)
{
    m_options = loadScanOptions();
}

void ScannerSetup::setIp(const QString &value)
{
    const QString trimmed = value.trimmed();
    if (m_options.ip == trimmed)
        return;
    m_options.ip = trimmed;
    m_deviceLabels.clear();
    m_deviceIds.clear();
    m_sources.clear();
    m_modes.clear();
    m_modesValues.clear();
    m_resolutions.clear();
    m_resolutionValues.clear();
    m_deviceIndex = m_sourceIndex = m_modeIndex = m_resolutionIndex = -1;
    m_info = tr("Discover scanners at this address.");
    m_working = false;
    emit changed();
}

void ScannerSetup::setLandscape(bool value)
{
    if (m_options.landscape == value)
        return;
    m_options.landscape = value;
    emit changed();
}

void ScannerSetup::setWorking(bool working, const QString &info)
{
    m_working = working;
    m_info = info;
    emit changed();
}

void ScannerSetup::reload()
{
    m_options = loadScanOptions();
    m_deviceLabels.clear();
    m_deviceIds.clear();
    m_sources.clear();
    m_modes.clear();
    m_modesValues.clear();
    m_resolutions.clear();
    m_resolutionValues.clear();
    m_deviceIndex = m_sourceIndex = m_modeIndex = m_resolutionIndex = -1;
    emit changed();
    discover();
}

void ScannerSetup::discover()
{
    setWorking(true, tr("Discovering local scanners…"));
    m_cancel = std::make_shared<std::atomic_bool>(false);
    auto *watch = new QFutureWatcher<QPair<QList<Device>, QString>>(this);
    connect(watch, &QFutureWatcherBase::finished, this, [this, watch] {
        const auto response = watch->result();
        watch->deleteLater();
        m_deviceLabels.clear();
        m_deviceIds.clear();
        for (const auto &entry : response.first) {
            m_deviceLabels.append(entry.label);
            m_deviceIds.append(entry.id);
        }
        if (response.first.isEmpty()) {
            m_deviceIndex = -1;
            setWorking(false, response.second);
            return;
        }
        m_deviceIndex = m_deviceIds.indexOf(m_options.device);
        if (m_deviceIndex < 0) {
            for (int i = 0; i < m_deviceIds.size(); ++i)
                if (m_deviceIds.at(i).startsWith("airscan:")) {
                    m_deviceIndex = i;
                    break;
                }
        }
        if (m_deviceIndex < 0)
            m_deviceIndex = 0;
        emit changed();
        probe({}, {}, true);
    });
    watch->setFuture(QtConcurrent::run([address = m_options.ip, flag = m_cancel] {
        QString error;
        const auto devices = SaneScanner::discover(address, flag, &error);
        return qMakePair(devices, error);
    }));
}

void ScannerSetup::chooseDevice(int index)
{
    if (index < 0 || index >= m_deviceIds.size() || m_working)
        return;
    m_deviceIndex = index;
    emit changed();
    probe({}, {}, true);
}

void ScannerSetup::chooseSource(int index)
{
    if (index < 0 || index >= m_sources.size() || m_working)
        return;
    m_sourceIndex = index;
    emit changed();
    probe(m_sources.at(index), {}, false);
}

void ScannerSetup::chooseMode(int index)
{
    if (index < 0 || index >= m_modesValues.size() || m_working)
        return;
    m_modeIndex = index;
    emit changed();
    probe(m_sourceIndex >= 0 ? m_sources.at(m_sourceIndex) : QString{},
          m_modesValues.at(index), false);
}

void ScannerSetup::probe(const QString &requestedSource, const QString &requestedMode, bool initial)
{
    if (m_deviceIndex < 0 || m_deviceIndex >= m_deviceIds.size())
        return;
    const QString scanner = m_deviceIds.at(m_deviceIndex);
    const int dpi = m_resolutionIndex >= 0 ? m_resolutionValues.at(m_resolutionIndex) : m_options.dpi;
    const QString previousMode = m_modeIndex >= 0 ? m_modesValues.at(m_modeIndex) : QString{};
    m_resolutions.clear();
    m_resolutionValues.clear();
    m_resolutionIndex = -1;
    setWorking(true, tr("Reading scanner options…"));

    m_cancel = std::make_shared<std::atomic_bool>(false);
    auto *watch = new QFutureWatcher<Capabilities>(this);
    connect(watch, &QFutureWatcherBase::finished, this,
            [this, watch, requestedSource, requestedMode, previousMode, dpi] {
        const Capabilities caps = watch->result();
        watch->deleteLater();
        if (!caps.error.isEmpty()) {
            setWorking(false, caps.error);
            return;
        }
        m_sources = caps.sources;
        if (m_sources.isEmpty())
            m_sources.append(tr("Backend default"));
        m_sourceIndex = m_sources.indexOf(requestedSource);
        if (m_sourceIndex < 0)
            m_sourceIndex = 0;

        m_modes.clear();
        m_modesValues.clear();
        for (const auto &name : caps.modes) {
            m_modes.append(modeLabel(name));
            m_modesValues.append(name);
        }
        if (m_modes.isEmpty()) {
            m_modes.append(tr("Backend default"));
            m_modesValues.append(QString{});
        }
        const QString preferredMode = requestedMode.isEmpty()
            ? (previousMode.isEmpty() ? m_options.mode : previousMode) : requestedMode;
        m_modeIndex = m_modesValues.indexOf(preferredMode);
        if (m_modeIndex < 0)
            m_modeIndex = 0;

        if (requestedMode.isEmpty() && !m_modesValues.at(m_modeIndex).isEmpty()) {
            emit changed();
            probe(m_sources.at(m_sourceIndex), m_modesValues.at(m_modeIndex), false);
            return;
        }

        for (const int value : caps.resolutions) {
            m_resolutions.append(tr("%1 DPI").arg(value));
            m_resolutionValues.append(value);
        }
        m_resolutionIndex = m_resolutionValues.indexOf(dpi);
        if (m_resolutionIndex < 0 && !m_resolutionValues.isEmpty())
            m_resolutionIndex = 0;

        const QString message = m_resolutions.isEmpty()
            ? tr("The backend did not report supported resolutions.")
            : caps.maximumMm.isValid() && !caps.maximumMm.isEmpty()
                ? tr("Maximum source area: %1 × %2 mm. Dupleo captures A4 at 210 × 297 mm.")
                      .arg(caps.maximumMm.width(), 0, 'f', 1)
                      .arg(caps.maximumMm.height(), 0, 'f', 1)
                : tr("Scanner options are ready.");
        setWorking(false, message);
    });
    watch->setFuture(QtConcurrent::run([scanner, requestedSource, requestedMode, initial,
                                        preferred = m_options.source, flag = m_cancel] {
        auto caps = SaneScanner::capabilities(scanner, requestedSource, requestedMode, flag);
        if (initial && caps.error.isEmpty() && !caps.sources.isEmpty()) {
            QString use = caps.sources.contains(preferred) ? preferred : QString{};
            if (use.isEmpty())
                for (const auto &name : caps.sources)
                    if (name.contains("ADF", Qt::CaseInsensitive) || name.contains("Feeder", Qt::CaseInsensitive)) {
                        use = name;
                        break;
                    }
            if (!use.isEmpty())
                caps = SaneScanner::capabilities(scanner, use, {}, flag);
            if (!use.isEmpty() && caps.sources.removeOne(use))
                caps.sources.prepend(use);
        }
        return caps;
    }));
}

void ScannerSetup::apply()
{
    if (!canAccept() || m_deviceIndex < 0)
        return;
    ScanOptions chosen = m_options;
    chosen.mock = false;
    chosen.device = m_deviceIds.at(m_deviceIndex);
    chosen.source = m_sourceIndex >= 0 && m_sourceIndex < m_sources.size() &&
                    m_sources.at(m_sourceIndex) != tr("Backend default")
        ? m_sources.at(m_sourceIndex) : QString{};
    chosen.mode = m_modeIndex >= 0 && m_modeIndex < m_modesValues.size()
        ? m_modesValues.at(m_modeIndex) : QString{};
    chosen.dpi = m_resolutionIndex >= 0 ? m_resolutionValues.at(m_resolutionIndex) : m_options.dpi;
    const QVariantMap profiles = QSettings().value("scanner/profiles").toMap();
    chosen.order = Order::fromJson(QJsonObject::fromVariantMap(profiles.value(chosen.device).toMap()));
    m_options = chosen;
    storeScanOptions(chosen);
    emit changed();
    emit applied();
}
}
