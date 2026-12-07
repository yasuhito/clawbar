import QtQuick
import qs.Ui

// Clawbar owns its accessibility contract independently of the shell kit.
BarIconButton {
  id: root

  required property string statusSummary

  Accessible.role: Accessible.Button
  Accessible.name: "Clawbar"
  Accessible.description: statusSummary + ". Press to toggle the panel. Middle-click to refresh."
  Accessible.focusable: true
  Accessible.focused: activeFocus
  Accessible.onPressAction: root.pressed(Qt.LeftButton)
}
