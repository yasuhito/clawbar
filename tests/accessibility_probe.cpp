#include <QAccessible>
#include <QAccessibleActionInterface>
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <iostream>
#include <stdexcept>

class AccessibilityProbe {
public:
    static void require(bool condition, const char *message) {
        if (!condition)
            throw std::runtime_error(message);
    }

    static QAccessibleInterface *find(QAccessibleInterface *root, const QString &name) {
        if (!root)
            return nullptr;
        if (root->text(QAccessible::Name) == name)
            return root;
        for (int i = 0; i < root->childCount(); ++i) {
            if (auto *found = find(root->child(i), name))
                return found;
        }
        return nullptr;
    }

    static QAccessibleInterface *control(QAccessibleInterface *tree, const QString &name,
                                         QAccessible::Role role) {
        auto *item = find(tree, name);
        require(item != nullptr, qPrintable("Missing accessible control: " + name));
        require(item->role() == role, qPrintable("Wrong accessible role: " + name));
        return item;
    }

    static void press(QAccessibleInterface *item) {
        auto *actions = item->actionInterface();
        require(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()),
                "Missing press Action");
        actions->doAction(QAccessibleActionInterface::pressAction());
        QCoreApplication::processEvents();
    }

    static void checkNavigation(QQuickWindow &window, QObject &fixture,
                                QAccessibleInterface *from, QAccessibleInterface *to,
                                const QString &selectedKey, Qt::Key key) {
        press(from);
        from->actionInterface()->doAction(QAccessibleActionInterface::setFocusAction());
        QCoreApplication::processEvents();
        require(from->state().focused, "Navigation must start at the accessible focused row");
        const int before = fixture.property("activationCount").toInt();
        QTest::keyClick(&window, Qt::Key_Down);
        require(fixture.property("selectedKey").toString() == selectedKey,
                "Down did not move selection to the next row");
        QTest::keyClick(&window, key);
        require(fixture.property("selectedKey").toString() == selectedKey,
                "Activation reselected the stale focused row");
        require(to->state().focused && !from->state().focused,
                "Keyboard focus did not follow selection");
        require(fixture.property("activationCount").toInt() == before + 1,
                "Selected row must activate exactly once");
    }

    static void checkBusyNavigation(QQuickWindow &window, QObject &fixture,
                                    QAccessibleInterface *candidate) {
        press(candidate);
        candidate->actionInterface()->doAction(QAccessibleActionInterface::setFocusAction());
        fixture.setProperty("verifying", true);
        require(!candidate->state().focused && window.activeFocusItem()
                && window.activeFocusItem()->isEnabled(),
                "Verification stranded focus on a disabled candidate");
        const int before = fixture.property("activationCount").toInt();
        const int closes = fixture.property("dismissCount").toInt();
        QTest::keyClick(&window, Qt::Key_Down);
        require(fixture.property("selectedKey").toString() == "candidate:other",
                "Down stopped working after verification started");
        QTest::keyClick(&window, Qt::Key_Return);
        require(fixture.property("activationCount").toInt() == before,
                "Busy keyboard verification was not blocked");
        QTest::keyClick(&window, Qt::Key_Escape);
        require(fixture.property("dismissCount").toInt() == closes + 1,
                "Escape stopped working after verification started");
        fixture.setProperty("verifying", false);
        std::cout << "PASS Down and Escape after verification starts; busy activation blocked\n";
    }

    static void checkSnapshotFocus(QQuickWindow &window, QObject &fixture,
                                   QAccessibleInterface *node) {
        press(node);
        auto *dispatcher = qobject_cast<QQuickItem *>(&fixture);
        dispatcher->forceActiveFocus();
        require(window.activeFocusItem() == dispatcher, "Dispatcher was not focused");
        require(QMetaObject::invokeMethod(&fixture, "rebuildRows"), "Snapshot rebuild failed");
        QCoreApplication::processEvents();
        require(fixture.property("selectedKey").toString() == "node:test",
                "Snapshot rebuild changed selection");
        require(window.activeFocusItem() == dispatcher,
                "Same-selection snapshot rebuild stole dispatcher focus");
        QTest::keyClick(&window, Qt::Key_Down);
        require(fixture.property("selectedKey").toString() == "agent:test",
                "Down failed after snapshot rebuild");
        fixture.setProperty("selectedKey", "node:test");
        require(window.activeFocusItem() != dispatcher, "Selected row was not focused");
        require(QMetaObject::invokeMethod(&fixture, "rebuildRows"), "Focused snapshot rebuild failed");
        QCoreApplication::processEvents();
        require(window.activeFocusItem() != nullptr, "Focused row replacement lost keyboard focus");
        QTest::keyClick(&window, Qt::Key_Down);
        require(fixture.property("selectedKey").toString() == "agent:test",
                "Down failed after focused row replacement");
        std::cout << "PASS same-selection snapshot rebuild preserves dispatcher focus and navigation\n"
                  << "PASS focused row replacement retains keyboard navigation\n";
    }

    static void snapshot(QObject &fixture, int mode) {
        require(QMetaObject::invokeMethod(&fixture, "snapshot", Q_ARG(QVariant, QVariant(mode))),
                "Snapshot replacement failed");
        QCoreApplication::processEvents();
    }

    static void checkPanelSelection(QQuickWindow &window, QObject &fixture) {
        auto tree = [&] { return QAccessible::queryAccessibleInterface(&window); };
        auto selected = [&] { return fixture.property("selectedKey").toString(); };
        auto *dispatcher = qvariant_cast<QQuickItem *>(fixture.property("focusTarget"));
        require(dispatcher, "Missing panel dispatcher");
        require(selected() == "node:a", "Initial panel selection must use the first row");
        press(control(tree(), "Node B", QAccessible::ListItem));
        dispatcher->forceActiveFocus();
        snapshot(fixture, 0);
        require(selected() == "node:b" && fixture.property("selectedIndexHint").toInt() == 1,
                "Retained row changed selection on snapshot replacement");
        require(window.activeFocusItem() == dispatcher,
                "Unchanged panel selection stole dispatcher focus");
        std::cout << "PASS panel retained row preserves selection and dispatcher focus\n";

        snapshot(fixture, 1);
        require(selected() == "automation:a" && fixture.property("selectedIndex").toInt() == 1,
                "Removed selected row must fall back to the row at its previous index");
        require(control(tree(), "Automation A", QAccessible::ListItem)->state().focused,
                "Fallback selection must focus the new selected row");
        require(find(tree(), "Unknown · Automation Failure"), "Fallback detail did not expand");
        QTest::keyClick(&window, Qt::Key_Down);
        require(selected() == "agent:a", "Down failed after selected row disappeared");
        require(control(tree(), "Agent A", QAccessible::ListItem)->state().focused,
                "Focus must follow a real keyboard selection change");
        const int closes = fixture.property("closeCount").toInt();
        QTest::keyClick(&window, Qt::Key_Escape);
        require(fixture.property("closeCount").toInt() == closes + 1,
                "Escape failed after selected row disappeared");
        std::cout << "PASS panel removed row uses previous index, details, focus, Down and Escape\n";

        snapshot(fixture, 0);
        press(control(tree(), "Automation A", QAccessible::ListItem));
        require(fixture.property("selectedIndexHint").toInt() == 3, "Wrong last-row index hint");
        snapshot(fixture, 1);
        require(selected() == "automation:a" && fixture.property("selectedIndexHint").toInt() == 1,
                "Retained row must update its index hint when earlier rows disappear");
        snapshot(fixture, 0);
        press(control(tree(), "Automation A", QAccessible::ListItem));
        snapshot(fixture, 3);
        require(selected() == "agent:a" && fixture.property("selectedIndex").toInt() == 0,
                "Removed last row must clamp the previous index to remaining rows");
        snapshot(fixture, 0);
        press(control(tree(), "Node A", QAccessible::ListItem));
        require(find(tree(), "TestOS"), "Selected Node detail missing");
        snapshot(fixture, 1);
        require(selected() == "agent:a", "Removed first row must fall back to first remaining row");
        require(!find(tree(), "TestOS") && !find(tree(), "Node A"),
                "Removed Node and detail remained accessible");
        require(find(tree(), "Task result None"), "Fallback Agent detail missing");
        snapshot(fixture, 0);
        press(control(tree(), "Node B", QAccessible::ListItem));
        snapshot(fixture, 2);
        require(selected().isEmpty() && fixture.property("selectedIndex").toInt() == -1
                && fixture.property("selectedKind").toString().isEmpty(),
                "Empty snapshot must clear selection, index, and kind");
        require(window.activeFocusItem() && window.activeFocusItem()->isEnabled(),
                "Empty snapshot lost keyboard focus");
        QTest::keyClick(&window, Qt::Key_Escape);
        require(fixture.property("closeCount").toInt() == closes + 2,
                "Escape failed with no remaining rows");
        snapshot(fixture, 0);
        require(selected() == "node:a", "Rows reappearing must select the first row");
        std::cout << "PASS panel first-row fallback, empty selection, and reappearance\n";
    }

    static void run(QQuickWindow &window, QObject &fixture) {
        auto *tree = QAccessible::queryAccessibleInterface(&window);
        require(tree && tree->childCount() > 0, "Window accessibility tree is empty");
        auto *node = control(tree, "Test Node", QAccessible::ListItem);
        auto *agent = control(tree, "Test Agent", QAccessible::ListItem);
        auto *automation = control(tree, "Test Automation", QAccessible::ListItem);
        auto *candidate = control(tree, "Test Candidate", QAccessible::Button);
        require(node->text(QAccessible::Description).contains("Healthy"), "Healthy state missing");
        require(agent->text(QAccessible::Description).contains("Registered Agent"), "Registration missing");
        require(agent->text(QAccessible::Description).contains("Task:"), "Task result missing");
        require(automation->text(QAccessible::Description).contains("Automation Failure"), "Automation state missing");
        require(candidate->text(QAccessible::Description).contains("Verify"), "Verify state missing");
        require(node->state().selectable && !node->state().selected, "Initial selection wrong");
        require(node->state().focusable && !node->state().focused, "Selection must not fake focus");
        require(!find(tree, "TestOS"), "Collapsed detail leaked");
        press(node);
        require(node->state().selected, "Press did not select Node");
        node->actionInterface()->doAction(QAccessibleActionInterface::setFocusAction());
        QCoreApplication::processEvents();
        require(node->state().focused, "Actual row focus was not exposed");
        QTest::keyClick(&window, Qt::Key_Return);
        require(fixture.property("activationCount").toInt() == 2, "Focused row keyboard activation failed");
        QTest::qWait(250);
        require(find(tree, "TestOS"), "Selected detail missing");
        press(agent);
        require(agent->state().selected && !node->state().selected, "Selection did not move");
        require(!find(tree, "TestOS"), "Collapsing detail leaked during animation");
        QTest::qWait(250);
        require(!find(tree, "TestOS"), "Collapsed detail remained in tree");
        press(automation);
        require(automation->state().selected, "Automation selection failed");
        press(candidate);
        require(fixture.property("activationCount").toInt() == 5, "Candidate verification not dispatched");
        fixture.setProperty("verifying", true);
        require(candidate->text(QAccessible::Description).contains("Verifying"), "Busy state missing");
        require(candidate->state().disabled, "Busy candidate not disabled");
        press(candidate);
        require(fixture.property("activationCount").toInt() == 5, "Repeated verification was not blocked");
        auto *button = control(tree, "Clawbar", QAccessible::Button);
        require(button->text(QAccessible::Description).contains("Healthy Gateway"), "Bar status missing");
        press(button);
        require(fixture.property("barPressCount").toInt() == 1, "Bar press not dispatched");
        fixture.setProperty("barSummary", "Offline Gateway");
        require(button->text(QAccessible::Description).contains("Offline Gateway"), "Bar status did not update");

        fixture.setProperty("verifying", false);
        auto *other = control(tree, "Other Candidate", QAccessible::Button);
        for (auto key : {Qt::Key_Return, Qt::Key_Enter, Qt::Key_Space}) {
            checkNavigation(window, fixture, node, agent, "agent:test", key);
            checkNavigation(window, fixture, candidate, other, "candidate:other", key);
            require(fixture.property("lastActivatedKey").toString() == "candidate:other",
                    "Verification targeted the stale candidate");

            // Navigate first, then enter busy state just as verification starts.
            press(candidate);
            candidate->actionInterface()->doAction(QAccessibleActionInterface::setFocusAction());
            QTest::keyClick(&window, Qt::Key_Down);
            fixture.setProperty("verifying", true);
            const int before = fixture.property("activationCount").toInt();
            QTest::keyClick(&window, key);
            press(candidate);
            press(other);
            require(fixture.property("activationCount").toInt() == before,
                    "Busy navigation allowed keyboard or accessible verification");
            require(fixture.property("selectedKey").toString() == "candidate:other",
                    "Busy activation changed candidate selection");
            fixture.setProperty("verifying", false);
            press(other);
            require(fixture.property("activationCount").toInt() == before + 1
                    && fixture.property("lastActivatedKey").toString() == "candidate:other",
                    "Candidate verification did not recover after busy state");
        }
        checkBusyNavigation(window, fixture, candidate);
        // Rebuilding destroys the old Node interface, so do this after all row-interface checks.
        checkSnapshotFocus(window, fixture, node);
        std::cout << "PASS focus Node, Down to Agent, Return/Enter/Space activate Agent once\n"
                  << "PASS candidate navigation targets selection; busy keyboard/Press guard and recovery\n";
    }
};

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    QAccessible::setActive(true);
    QQmlEngine engine;
    engine.addImportPath(QString::fromLocal8Bit(argv[2]));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    std::unique_ptr<QObject> fixture(component.create());
    if (!fixture) {
        std::cerr << component.errorString().toStdString();
        return 1;
    }
    QQuickWindow window;
    auto *item = qobject_cast<QQuickItem *>(fixture.get());
    item->setParentItem(window.contentItem());
    window.resize(500, 800);
    window.show();
    QTest::qWait(50);
    try {
        if (argc > 3 && QString::fromLocal8Bit(argv[3]) == "panel")
            AccessibilityProbe::checkPanelSelection(window, *fixture);
        else
            AccessibilityProbe::run(window, *fixture);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Qt accessibility tree and Actions passed\n";
}
