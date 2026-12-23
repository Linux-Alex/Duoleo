import QtQuick
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami

QQC.ToolButton {
    id: button

    property string label
    property string shortcut
    property string iconName

    text: button.label
    display: QQC.AbstractButton.IconOnly
    icon.name: button.iconName

    QQC.ToolTip.text: button.shortcut.length > 0 ? button.label + " (" + button.shortcut + ")" : button.label
    QQC.ToolTip.visible: hovered

    Shortcut {
        sequence: button.shortcut
        enabled: button.enabled && button.visible
        onActivated: button.clicked()
    }
}
