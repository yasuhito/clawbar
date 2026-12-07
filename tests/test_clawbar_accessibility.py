"""Exercise actual Qt accessibility interfaces without touching the desktop shell."""

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class AccessibilityTests(unittest.TestCase):
    def test_runtime_accessibility_tree_and_actions(self):
        self.run_probe(FIXTURE, "rows")

    def test_panel_snapshot_selection(self):
        fixture = (ROOT / "tests/qml/PanelProbe.qml").read_text(encoding="utf-8")
        self.run_probe(fixture, "panel")

    def run_probe(self, fixture_source, mode):
        if not shutil.which("pkg-config") or not shutil.which("c++"):
            self.skipTest("Qt accessibility probe requires pkg-config and c++")
        packages = ["Qt6Quick", "Qt6Qml", "Qt6Test"]
        available = subprocess.run(["pkg-config", "--exists", *packages], check=False)
        if available.returncode:
            self.skipTest("Qt6 development libraries required")
        flags = subprocess.check_output(
            ["pkg-config", "--cflags", "--libs", *packages], text=True
        ).split()
        with tempfile.TemporaryDirectory(prefix="clawbar-accessibility-") as directory:
            temporary = Path(directory)
            # Substitute only shell-owned imports, never Clawbar declarations.
            for module, type_name, declaration in [
                ("Commons", "Style", "singleton Style 1.0 Style.qml"),
                ("Commons", "Color", "singleton Color 1.0 Color.qml"),
                ("Ui", "BarIconButton", "BarIconButton 1.0 BarIconButton.qml"),
                ("Ui", "KeyboardPanel", "KeyboardPanel 1.0 KeyboardPanel.qml"),
                ("Ui", "PanelKeyCatcher", "PanelKeyCatcher 1.0 PanelKeyCatcher.qml"),
            ]:
                target = temporary / "qs" / module
                target.mkdir(parents=True, exist_ok=True)
                module_file = target / "qmldir"
                if not module_file.exists():
                    module_file.write_text(f"module qs.{module}\n", encoding="utf-8")
                with module_file.open("a", encoding="utf-8") as stream:
                    stream.write(f"{declaration}\n")
                shutil.copy(ROOT / "tests/qml" / f"{type_name}.qml", target)
            binary = temporary / "probe"
            subprocess.run(
                [
                    "c++",
                    "-std=c++17",
                    "-fPIC",
                    str(ROOT / "tests/accessibility_probe.cpp"),
                    "-o",
                    str(binary),
                    *flags,
                ],
                check=True,
            )
            fixture = temporary / "Probe.qml"
            fixture.write_text(
                fixture_source.replace("@ROOT@", ROOT.as_uri()), encoding="utf-8"
            )
            environment = os.environ.copy()
            environment.update(
                QT_QPA_PLATFORM="offscreen",
                QT_QUICK_BACKEND="software",
                XDG_STATE_HOME=str(temporary / "state"),
                XDG_CACHE_HOME=str(temporary / "cache"),
            )
            result = subprocess.run(
                [str(binary), str(fixture), str(temporary), mode],
                env=environment,
                text=True,
                capture_output=True,
                timeout=30,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


FIXTURE = """
import QtQuick
import "@ROOT@"
import "@ROOT@/ClawbarPresentation.js" as Presentation
import "@ROOT@/ClawbarColor.js" as Colors

Item {
  id: root
  width: 500
  height: 800
  property string selectedKey: ""
  property int activationCount: 0
  property int barPressCount: 0
  property string barSummary: "Healthy Gateway"
  property bool verifying: false
  property int dismissCount: 0
  function rebuildRows() { nodeSection.rows = nodeSection.rows.slice() }
  property string lastActivatedKey: ""
  readonly property var selectionKeys: ["node:test", "agent:test", "automation:test",
    "candidate:test", "candidate:other"]
  focus: true
  // Inert panel dispatcher: the same selection transition as ClawbarPanel,
  // reached by real key propagation from the focused Operational Row.
  Keys.onPressed: event => {
    if (event.key === Qt.Key_Down) {
      const next = Presentation.moveFocus(
        Presentation.indexForKey(selectionKeys, selectedKey), selectionKeys.length, 1)
      selectedKey = selectionKeys[next]
      event.accepted = true
    } else if (event.key === Qt.Key_Escape) {
      dismissCount++
      event.accepted = true
    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
               || event.key === Qt.Key_Space) {
      if (!verifying || !selectedKey.startsWith("candidate:")) {
        lastActivatedKey = selectedKey
        activationCount++
      }
      event.accepted = true
    }
  }
  readonly property var palette: Colors.makePalette({
    foreground: "#ffffff", accent: "#88aaff", urgent: "#ff4444",
    muted: "#aaaaaa", healthy: "#00ff00", warning: "#ffff00",
    panelSurface: "#111111", selectedSurface: "#222222", fontFamily: "sans-serif"
  })
  Column {
    width: parent.width
    RowSection {
      id: nodeSection
      width: parent.width
      rows: [Presentation.nodeViewModel({key: "node:test", name: "Test Node",
        state: "healthy", platform: "TestOS"}, false, "")]
      rowPalette: root.palette
      selectedKey: root.selectedKey
      nowMs: 0
      motionEnabled: true
      fadeDuration: 120
      expandDuration: 180
      onRowActivated: vm => { root.selectedKey = vm.key; root.activationCount++ }
    }
    RowSection {
      width: parent.width
      rows: [Presentation.agentViewModel({key: "agent:test", name: "Test Agent",
        taskResult: {state: "none"}}, false, ""),
        Presentation.automationViewModel({id: "test", name: "Test Automation",
        enabled: true, lastResult: "error"}, false, "")]
      rowPalette: root.palette
      selectedKey: root.selectedKey
      nowMs: 0
      motionEnabled: true
      fadeDuration: 120
      expandDuration: 180
      onRowActivated: vm => { root.selectedKey = vm.key; root.activationCount++ }
    }
    RowSection {
      width: parent.width
      rows: [Presentation.candidateViewModel({key: "candidate:test", name: "Test Candidate"}),
        Presentation.candidateViewModel({key: "candidate:other", name: "Other Candidate"})]
      rowPalette: root.palette
      selectedKey: root.selectedKey
      nowMs: 0
      motionEnabled: false
      fadeDuration: 0
      expandDuration: 0
      interactive: !root.verifying
      activeActionLabel: root.verifying ? "Verifying…" : ""
      onRowActivated: vm => {
        root.selectedKey = vm.key
        root.lastActivatedKey = vm.key
        root.activationCount++
      }
    }
    // The inert bar adapter only counts signals; it cannot open a panel.
    ClawbarButton {
      width: 40
      height: 40
      statusSummary: root.barSummary
      onPressed: buttonCode => { if (buttonCode === Qt.LeftButton) root.barPressCount++ }
    }
  }
}
"""
