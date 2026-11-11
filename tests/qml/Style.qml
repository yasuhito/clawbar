pragma Singleton
import QtQuick

// Inert layout adapter: no shell singleton, processes, or desktop access.
QtObject {
  readonly property int cornerRadius: 4
  function space(value) { return value }
  function fontPx(value) { return 12 * value }
  function fontToken(name, fallback) { return fallback }
  function selectedFillFor(foreground, accent) { return "#222222" }
}
