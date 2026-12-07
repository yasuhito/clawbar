pragma Singleton
import QtQuick

// Inert shell palette for the production panel.
QtObject {
  readonly property color foreground: "#ffffff"
  readonly property color background: "#111111"
  readonly property color muted: "#aaaaaa"
  readonly property color accent: "#88aaff"
  readonly property color urgent: "#ff4444"
  function composed(section, alpha, fallback, opacity) { return fallback }
}
