import QtQuick

// Inert semantic key adapter. The external full-panel probe additionally
// exercises the installed shell dispatcher without connecting to the shell.
Item {
  signal moveRequested(int dx, int dy)
  signal activateRequested()
  signal closeRequested()
  signal textKey(string text, int modifiers)
  focus: true
  Keys.priority: Keys.BeforeItem
  Keys.onPressed: event => {
    if (event.key === Qt.Key_Down) {
      moveRequested(0, 1)
    } else if (event.key === Qt.Key_Up) {
      moveRequested(0, -1)
    } else if (event.key === Qt.Key_Escape) {
      closeRequested()
    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
               || event.key === Qt.Key_Space) {
      activateRequested()
    } else {
      textKey(event.text, event.modifiers)
    }
    event.accepted = true
  }
}
