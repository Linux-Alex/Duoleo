#include "ui/window.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

namespace dupleo {

ScanOptions loadScanOptions()
{
    return ScanOptions::fromJson(QJsonObject::fromVariantMap(QSettings().value("scanner/options").toMap()));
}

void storeScanOptions(const ScanOptions &options)
{
    QSettings settings;
    settings.setValue("scanner/options", options.json().toVariantMap());
}

namespace {
class ScannerDialog final : public QDialog {
    Q_DECLARE_TR_FUNCTIONS(ScannerDialog)
public:
    ScannerDialog(QWidget *parent, const ScanOptions &initial) : QDialog(parent), options(initial)
    {
        setWindowTitle(tr("Scanner Settings"));
        setMinimumWidth(530);
        auto *layout = new QVBoxLayout(this);
        auto *form = new QFormLayout;
        auto *network = new QHBoxLayout;
        ip = new QLineEdit(initial.ip);
        discover = new QPushButton(tr("Discover"));
        network->addWidget(ip);
        network->addWidget(discover);
        device = new QComboBox;
        source = new QComboBox;
        mode = new QComboBox;
        resolution = new QComboBox;
        orientation = new QComboBox;
        orientation->addItem(tr("Landscape"), true);
        orientation->addItem(tr("Portrait"), false);
        orientation->setCurrentIndex(initial.landscape ? 0 : 1);
        info = new QLabel;
        info->setWordWrap(true);
        form->addRow(tr("Scanner IP address"), network);
        form->addRow(tr("Scanner and backend"), device);
        form->addRow(tr("Source"), source);
        form->addRow(tr("Colour mode"), mode);
        form->addRow(tr("Resolution"), resolution);
        form->addRow(tr("A4 orientation"), orientation);
        layout->addLayout(form);
        layout->addWidget(info);
        buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &ScannerDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &ScannerDialog::reject);
        connect(discover, &QPushButton::clicked, this, [this] { findDevices(); });
        connect(device, &QComboBox::activated, this, [this] { probe({}, {}, true); });
        connect(source, &QComboBox::activated, this, [this] { probe(source->currentData().toString(), {}, false); });
        connect(mode, &QComboBox::activated, this, [this] {
            probe(source->currentData().toString(), mode->currentData().toString(), false);
        });
        connect(ip, &QLineEdit::textEdited, this, [this] {
            device->clear();
            source->clear();
            mode->clear();
            resolution->clear();
            ready(false, tr("Discover scanners at this address."));
        });
        QTimer::singleShot(0, this, [this] { findDevices(); });
    }

    ~ScannerDialog() override { if (cancel) *cancel = true; }

    ScanOptions result() const
    {
        ScanOptions chosen = options;
        chosen.ip = ip->text().trimmed();
        chosen.mock = false;
        chosen.device = device->currentData().toString();
        chosen.source = source->currentData().toString();
        chosen.mode = mode->currentData().toString();
        chosen.dpi = resolution->currentData().toInt();
        chosen.landscape = orientation->currentData().toBool();
        const QVariant saved = QSettings().value("scanner/profiles");
        chosen.order = Order::fromJson(QJsonObject::fromVariantMap(saved.toMap().value(chosen.device).toMap()));
        return chosen;
    }

private:
    ScanOptions options;
    QLineEdit *ip;
    QComboBox *device, *source, *mode, *resolution, *orientation;
    QPushButton *discover;
    QLabel *info;
    QDialogButtonBox *buttons;
    Cancel cancel;

    void ready(bool working, const QString &text)
    {
        ip->setEnabled(!working);
        discover->setEnabled(!working);
        device->setEnabled(!working);
        source->setEnabled(!working);
        mode->setEnabled(!working);
        resolution->setEnabled(!working);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(!working && resolution->count() > 0);
        info->setText(text);
    }

    void findDevices()
    {
        ready(true, tr("Discovering local scanners…"));
        device->clear();
        source->clear();
        mode->clear();
        resolution->clear();
        cancel = std::make_shared<std::atomic_bool>(false);
        auto *watch = new QFutureWatcher<QPair<QList<Device>, QString>>(this);
        connect(watch, &QFutureWatcherBase::finished, this, [this, watch] {
            const auto response = watch->result();
            watch->deleteLater();
            for (const auto &entry : response.first)
                device->addItem(entry.label, entry.id);
            if (response.first.isEmpty()) {
                ready(false, response.second);
                return;
            }
            const int last = device->findData(options.device);
            if (last >= 0)
                device->setCurrentIndex(last);
            else
                for (int i = 0; i < device->count(); ++i)
                    if (device->itemData(i).toString().startsWith("airscan:")) {
                        device->setCurrentIndex(i);
                        break;
                    }
            probe({}, {}, true);
        });
        watch->setFuture(QtConcurrent::run([address = ip->text().trimmed(), flag = cancel] {
            QString error;
            const auto devices = SaneScanner::discover(address, flag, &error);
            return qMakePair(devices, error);
        }));
    }

    void probe(const QString &requestedSource, const QString &requestedMode, bool initial)
    {
        const QString scanner = device->currentData().toString();
        const int dpi = resolution->currentData().toInt() ? resolution->currentData().toInt() : options.dpi;
        const QString previousMode = mode->currentData().toString();
        resolution->clear();
        ready(true, tr("Reading scanner options…"));
        cancel = std::make_shared<std::atomic_bool>(false);
        auto *watch = new QFutureWatcher<Capabilities>(this);
        connect(watch, &QFutureWatcherBase::finished, this, [this, watch, requestedSource, requestedMode, previousMode, dpi] {
            const Capabilities caps = watch->result();
            watch->deleteLater();
            if (!caps.error.isEmpty()) {
                ready(false, caps.error);
                return;
            }
            const QSignalBlocker holdSource(source);
            const QSignalBlocker holdMode(mode);
            source->clear();
            for (const auto &name : caps.sources)
                source->addItem(name, name);
            if (source->count() == 0)
                source->addItem(tr("Backend default"), QString{});
            const int s = source->findData(requestedSource);
            if (s >= 0)
                source->setCurrentIndex(s);
            mode->clear();
            for (const auto &name : caps.modes) {
                QString display = name;
                if (name == "Color") display = tr("Colour");
                if (name == "Gray") display = tr("Grayscale");
                if (name == "Lineart") display = tr("Black and white");
                mode->addItem(display, name);
            }
            if (mode->count() == 0)
                mode->addItem(tr("Backend default"), QString{});
            const QString preferredMode = requestedMode.isEmpty()
                ? (previousMode.isEmpty() ? options.mode : previousMode) : requestedMode;
            const int m = mode->findData(preferredMode);
            if (m >= 0)
                mode->setCurrentIndex(m);
            if (requestedMode.isEmpty() && !mode->currentData().toString().isEmpty()) {
                probe(source->currentData().toString(), mode->currentData().toString(), false);
                return;
            }
            for (const int value : caps.resolutions)
                resolution->addItem(tr("%1 DPI").arg(value), value);
            if (const int r = resolution->findData(dpi); r >= 0)
                resolution->setCurrentIndex(r);
            ready(false, resolution->count() == 0 ? tr("The backend did not report supported resolutions.") :
                caps.maximumMm.isValid() && !caps.maximumMm.isEmpty()
                ? tr("Maximum source area: %1 × %2 mm. Dupleo captures A4 at 210 × 297 mm.")
                    .arg(caps.maximumMm.width(), 0, 'f', 1).arg(caps.maximumMm.height(), 0, 'f', 1)
                : tr("Scanner options are ready."));
        });
        watch->setFuture(QtConcurrent::run([scanner, requestedSource, requestedMode, initial,
                                            preferred = options.source, flag = cancel] {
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
                // The selected source is passed explicitly before opening the dialog controls.
                if (!use.isEmpty() && caps.sources.removeOne(use))
                    caps.sources.prepend(use);
            }
            return caps;
        }));
    }
};
}

bool chooseScanner(QWidget *parent, ScanOptions &options)
{
    ScannerDialog dialog(parent, options);
    if (dialog.exec() != QDialog::Accepted)
        return false;
    options = dialog.result();
    storeScanOptions(options);
    return true;
}
}
