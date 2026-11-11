import QtQuick

// Only the inherited signal used by ClawbarButton; deliberately no Accessible
// declarations, so the real Clawbar-owned type must supply them itself.
Item {
  signal pressed(int buttonCode)
}
