import QtQuick
import "@ROOT@"
import "@ROOT@/ClawbarPresentation.js" as Presentation

ClawbarPanel {
  id: root
  width: 500
  height: 800
  healthy: "#00ff00"
  warning: "#ffff00"
  gatewaySignal: ({shape: "circle", tone: "healthy", label: "Healthy"})
  summary: "Test Gateway"
  nowMs: 0
  detailMotionEnabled: false
  panelModel: makeSnapshot(0)

  // Every replacement creates new section, row, and detail objects, as a
  // real Snapshot does. Modes 1/2/3 keep non-Nodes / no rows / only Agents.
  function snapshot(mode) { panelModel = makeSnapshot(mode) }
  function makeSnapshot(mode) {
    const nodes = mode === 0 ? [
      Presentation.nodeViewModel({key: "node:a", name: "Node A", state: "healthy", platform: "TestOS"}, false, ""),
      Presentation.nodeViewModel({key: "node:b", name: "Node B", state: "healthy"}, false, "")
    ] : []
    const agents = mode === 2 ? [] : [
      Presentation.agentViewModel({key: "agent:a", name: "Agent A", taskResult: {state: "none"}}, false, "")
    ]
    const automations = mode === 2 || mode === 3 ? [] : [
      Presentation.automationViewModel({id: "a", name: "Automation A", enabled: true, lastResult: "error"}, false, "")
    ]
    function section(kind, rows) {
      return {kind: kind, heading: kind, visible: rows.length > 0, unavailableText: "", emptyText: "", rows: rows}
    }
    return {
      historical: false, observedAt: "", generatedAt: "",
      setup: {visible: false, configurationGuidanceVisible: false, configurationGuidance: "", guidance: "", heading: "", error: "", errorCritical: false},
      sections: [section("candidate", []), section("node", nodes), section("agent", agents), section("automation", automations)]
    }
  }
}
