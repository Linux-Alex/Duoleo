#pragma once

#include "scanner/scanner.h"

#include <QFutureWatcher>
#include <QObject>

namespace dupleo {

ScanOptions loadScanOptions();
void storeScanOptions(const ScanOptions &options);

class ScannerSetup : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString ip READ ip WRITE setIp NOTIFY changed)
    Q_PROPERTY(QStringList devices READ devices NOTIFY changed)
    Q_PROPERTY(int deviceIndex READ deviceIndex NOTIFY changed)
    Q_PROPERTY(QStringList sources READ sources NOTIFY changed)
    Q_PROPERTY(int sourceIndex READ sourceIndex NOTIFY changed)
    Q_PROPERTY(QStringList modes READ modes NOTIFY changed)
    Q_PROPERTY(int modeIndex READ modeIndex NOTIFY changed)
    Q_PROPERTY(QStringList resolutions READ resolutions NOTIFY changed)
    Q_PROPERTY(int resolutionIndex READ resolutionIndex NOTIFY changed)
    Q_PROPERTY(bool landscape READ landscape WRITE setLandscape NOTIFY changed)
    Q_PROPERTY(bool working READ working NOTIFY changed)
    Q_PROPERTY(bool canAccept READ canAccept NOTIFY changed)
    Q_PROPERTY(QString info READ info NOTIFY changed)

public:
    explicit ScannerSetup(QObject *parent = nullptr);

    QString ip() const { return m_options.ip; }
    void setIp(const QString &value);

    QStringList devices() const { return m_deviceLabels; }
    int deviceIndex() const { return m_deviceIndex; }
    QStringList sources() const { return m_sources; }
    int sourceIndex() const { return m_sourceIndex; }
    QStringList modes() const { return m_modes; }
    int modeIndex() const { return m_modeIndex; }
    QStringList resolutions() const { return m_resolutions; }
    int resolutionIndex() const { return m_resolutionIndex; }
    bool landscape() const { return m_options.landscape; }
    void setLandscape(bool value);
    bool working() const { return m_working; }
    bool canAccept() const { return !m_working && !m_resolutions.isEmpty(); }
    QString info() const { return m_info; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void discover();
    Q_INVOKABLE void chooseDevice(int index);
    Q_INVOKABLE void chooseSource(int index);
    Q_INVOKABLE void chooseMode(int index);
    Q_INVOKABLE void apply();

signals:
    void changed();
    void applied();

private:
    ScanOptions m_options;
    QStringList m_deviceLabels, m_deviceIds;
    QStringList m_sources, m_modes, m_modesValues, m_resolutions;
    QList<int> m_resolutionValues;
    int m_deviceIndex = -1;
    int m_sourceIndex = -1;
    int m_modeIndex = -1;
    int m_resolutionIndex = -1;
    bool m_working = false;
    QString m_info;
    Cancel m_cancel;

    void setWorking(bool working, const QString &info);
    void probe(const QString &requestedSource, const QString &requestedMode, bool initial);
};
}
