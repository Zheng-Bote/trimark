/**
 * SPDX-License-Identifier: Apache-2.0
 * @file tst_outlinewidget.cpp
 * @brief Tests for the contents tree: nesting, placeholders, rebuilds.
 */
#include "widgets/OutlineWidget.hpp"

#include <QLabel>
#include <QPersistentModelIndex>
#include <QProxyStyle>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStackedLayout>
#include <QStyle>
#include <QTest>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include <memory>

using trimark::core::Outline;
using trimark::core::OutlineEntry;
using trimark::widgets::OutlineWidget;

namespace {

[[nodiscard]] OutlineEntry entry(int level, const QString& text, const QString& slug, int line)
{
    return OutlineEntry{level, text, QStringLiteral("user-content-") + slug, line};
}

[[nodiscard]] Outline manyEntries(int count)
{
    Outline outline;
    for (int index = 0; index < count; ++index) {
        outline.append(entry(1, QStringLiteral("Heading %1").arg(index),
                             QStringLiteral("heading-%1").arg(index), index + 1));
    }
    return outline;
}

/** @brief A style that activates an item on a single click, like KDE Breeze. */
class SingleClickStyle final : public QProxyStyle {
public:
    int styleHint(StyleHint hint, const QStyleOption* option = nullptr,
                  const QWidget* widget = nullptr,
                  QStyleHintReturn* returnData = nullptr) const override
    {
        if (hint == QStyle::SH_ItemView_ActivateItemOnSingleClick) {
            return 1;
        }
        return QProxyStyle::styleHint(hint, option, widget, returnData);
    }
};

} // namespace

class TestOutlineWidget : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void nestsHeadingsByLevel();
    void showsPlaceholdersWithoutHeadings();
    void rebuildsOnlyWhenTheOutlineChanges();
    void keepsSelectionByAnchorAndTheScrollValue();
    void activatesOncePerUserAction();
    void activatesOnceWithSingleClickStyles();
    void showsTheHeadingAsPlainText();
};

// document-outline AC-2: a heading is a child of the nearest preceding heading
// with a lower level; skipped levels nest under that heading, and a leading
// deep heading becomes a top-level item.
void TestOutlineWidget::nestsHeadingsByLevel()
{
    OutlineWidget widget;
    widget.setOutline({
        entry(3, QStringLiteral("Leading deep"), QStringLiteral("leading"), 1),
        entry(1, QStringLiteral("One"), QStringLiteral("one"), 2),
        entry(3, QStringLiteral("Skipped"), QStringLiteral("skipped"), 3),
        entry(2, QStringLiteral("Two"), QStringLiteral("two"), 4),
        entry(4, QStringLiteral("Deep"), QStringLiteral("deep"), 5),
    });

    QTreeWidget* tree = widget.tree();
    QCOMPARE(tree->topLevelItemCount(), 2);
    QTreeWidgetItem* leading = tree->topLevelItem(0);
    QCOMPARE(leading->text(0), QStringLiteral("Leading deep"));

    QTreeWidgetItem* one = tree->topLevelItem(1);
    QCOMPARE(one->text(0), QStringLiteral("One"));
    QCOMPARE(one->childCount(), 2);
    QCOMPARE(one->child(0)->text(0), QStringLiteral("Skipped"));
    QCOMPARE(one->child(1)->text(0), QStringLiteral("Two"));
    QCOMPARE(one->child(1)->childCount(), 1);
    QCOMPARE(one->child(1)->child(0)->text(0), QStringLiteral("Deep"));
    QVERIFY(one->isExpanded());
}

// document-outline AC-3: without a document the widget says so; a document
// without headings shows "No headings".
void TestOutlineWidget::showsPlaceholdersWithoutHeadings()
{
    OutlineWidget widget;
    QCOMPARE(widget.placeholder()->text(), QStringLiteral("No document open"));

    widget.setOutline({});
    QCOMPARE(widget.placeholder()->text(), QStringLiteral("No headings"));
    QCOMPARE(widget.tree()->topLevelItemCount(), 0);

    widget.setOutline({entry(1, QStringLiteral("A"), QStringLiteral("a"), 1)});
    QCOMPARE(widget.tree()->topLevelItemCount(), 1);

    widget.showNoDocument();
    QCOMPARE(widget.placeholder()->text(), QStringLiteral("No document open"));
    QCOMPARE(widget.tree()->topLevelItemCount(), 0);
    QVERIFY(!widget.tree()->isVisible() || widget.tree()->isHidden());
}

// document-outline AC-7: an equal outline changes nothing; a changed outline
// rebuilds the tree.
void TestOutlineWidget::rebuildsOnlyWhenTheOutlineChanges()
{
    OutlineWidget widget;
    const Outline first{
        entry(1, QStringLiteral("One"), QStringLiteral("one"), 1),
        entry(2, QStringLiteral("Two"), QStringLiteral("two"), 2),
    };
    widget.setOutline(first);

    QTreeWidgetItem* top = widget.tree()->topLevelItem(0);
    QVERIFY(top != nullptr);
    widget.tree()->setCurrentItem(top);
    const QPersistentModelIndex topIndex(widget.tree()->indexFromItem(top));
    QVERIFY(topIndex.isValid());

    // Equal outline: the model rows survive, so no rebuild happened.
    widget.setOutline(first);
    QVERIFY(topIndex.isValid());
    QCOMPARE(widget.tree()->topLevelItemCount(), 1);

    Outline changed = first;
    changed[1].text = QStringLiteral("Renamed");
    widget.setOutline(changed);
    QVERIFY(!topIndex.isValid());
    QCOMPARE(widget.tree()->topLevelItemCount(), 1);
    QCOMPARE(widget.tree()->topLevelItem(0)->child(0)->text(0), QStringLiteral("Renamed"));
}

// document-outline AC-7: a changed outline keeps the selected entry and the
// outline's vertical scroll value.
void TestOutlineWidget::keepsSelectionByAnchorAndTheScrollValue()
{
    OutlineWidget widget;
    widget.resize(240, 120);
    widget.show();

    const Outline first = manyEntries(40);
    widget.setOutline(first);

    QTreeWidget* tree = widget.tree();
    tree->setCurrentItem(tree->topLevelItem(20));
    tree->verticalScrollBar()->setValue(4);
    QVERIFY(widget.isVisible());

    Outline changed = first;
    changed.append(entry(1, QStringLiteral("Added"), QStringLiteral("added"), 41));
    widget.setOutline(changed);

    QVERIFY(widget.tree()->currentItem() != nullptr);
    QCOMPARE(widget.tree()->currentItem()->text(0), QStringLiteral("Heading 20"));
    QCOMPARE(widget.tree()->verticalScrollBar()->value(), 4);
}

// document-outline AC-4: a click and Enter both emit the activated entry once
// with its anchor, text, level and line.
void TestOutlineWidget::activatesOncePerUserAction()
{
    OutlineWidget widget;
    widget.resize(300, 200);
    widget.show();
    widget.setOutline({
        entry(1, QStringLiteral("One"), QStringLiteral("one"), 3),
        entry(2, QStringLiteral("Two"), QStringLiteral("two"), 7),
    });

    QSignalSpy spy(&widget, &OutlineWidget::headingActivated);
    QTreeWidgetItem* item = widget.tree()->topLevelItem(0)->child(0);
    const QRect rect = widget.tree()->visualRect(widget.tree()->indexFromItem(item));
    QVERIFY(rect.isValid());
    QTest::mouseClick(widget.tree()->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());

    QCOMPARE(spy.count(), 1);
    const auto activated = spy.at(0).at(0).value<OutlineEntry>();
    QCOMPARE(activated.anchor, QStringLiteral("user-content-two"));
    QCOMPARE(activated.text, QStringLiteral("Two"));
    QCOMPARE(activated.level, 2);
    QCOMPARE(activated.line, 7);

    widget.tree()->setFocus();
    QTRY_VERIFY(widget.tree()->hasFocus());
    widget.tree()->setCurrentItem(item);
    QTest::keyClick(widget.tree(), Qt::Key_Return);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(spy.at(1).at(0).value<OutlineEntry>().anchor, QStringLiteral("user-content-two"));
}

// document-outline AC-4: one click emits once also on styles that activate on a
// single click (SH_ItemView_ActivateItemOnSingleClick, e.g. KDE Breeze);
// itemActivated stays unconnected, so the style's second emission is harmless.
void TestOutlineWidget::activatesOnceWithSingleClickStyles()
{
    SingleClickStyle style;
    OutlineWidget widget;
    widget.resize(300, 200);
    widget.show();
    widget.tree()->setStyle(&style);
    QCOMPARE(widget.tree()->style()->styleHint(QStyle::SH_ItemView_ActivateItemOnSingleClick), 1);
    widget.setOutline({
        entry(1, QStringLiteral("One"), QStringLiteral("one"), 3),
        entry(1, QStringLiteral("Two"), QStringLiteral("two"), 7),
    });

    QSignalSpy spy(&widget, &OutlineWidget::headingActivated);
    QTreeWidgetItem* item = widget.tree()->topLevelItem(1);
    QVERIFY(item != nullptr);
    const QRect rect = widget.tree()->visualRect(widget.tree()->indexFromItem(item));
    QVERIFY(rect.isValid());
    QTest::mouseClick(widget.tree()->viewport(), Qt::LeftButton, Qt::NoModifier, rect.center());

    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).value<OutlineEntry>().anchor, QStringLiteral("user-content-two"));
}

// document-outline AC-6: the item text is the raw heading string, never
// interpreted as markup.
void TestOutlineWidget::showsTheHeadingAsPlainText()
{
    const QString raw = QStringLiteral("<img src=x onerror=\"alert(1)\"> & text");
    OutlineWidget widget;
    widget.setOutline({entry(2, raw, QStringLiteral("img-srcx-onerroralert1--text"), 1)});

    QTreeWidgetItem* item = widget.tree()->topLevelItem(0);
    QVERIFY(item != nullptr);
    QCOMPARE(item->text(0), raw);
    QCOMPARE(item->childCount(), 0);
    QCOMPARE(widget.tree()->columnCount(), 1);
}

QTEST_MAIN(TestOutlineWidget)
#include "tst_outlinewidget.moc"
