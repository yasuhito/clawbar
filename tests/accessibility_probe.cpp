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
        AccessibilityProbe::run(window, *fixture);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Qt accessibility tree and Actions passed\n";
}
