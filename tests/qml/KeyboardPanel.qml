import QtQuick

// No shell window, processes, or desktop access.
Item {
  property var bar: null
  property var focusTarget
  property real contentWidth
  property real contentHeight
  property int closeCount: 0
  function fittedContentWidth(value) { return value }
  function fittedContentHeight(value, limit) { return Math.min(value, limit) }
  function close() { closeCount++ }
}
