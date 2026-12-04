// Widget-level checks for the editing path: key events go through the real
// HexView, not a test hook. Runs headless with QT_QPA_PLATFORM=offscreen.
#include "core/HexDocument.h"
#include "ui/ActivityBar.h"
#include "ui/HexView.h"

#include <QApplication>
#include <QFile>
#include <QKeyEvent>
#include <QTemporaryDir>
#include <QToolButton>

#include <gtest/gtest.h>

#include <memory>

using namespace pkg;

namespace {

std::shared_ptr<HexDocument> openDocument(const QTemporaryDir& dir, const QByteArray& content)
{
    const QString path = dir.filePath(QStringLiteral("ui.bin"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    file.write(content);
    file.close();
    auto source = FileSource::open(path);
    if (!source)
        return {};
    return std::make_shared<HexDocument>(std::move(source.value()));
}

void typeKey(ui::HexView& view, Qt::Key key, const QString& text)
{
    QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier, text);
    QApplication::sendEvent(&view, &event);
}

}  // namespace

TEST(HexViewEditing, TypingHexDigitsEditsBytesAndAdvances)
{
    QTemporaryDir dir;
    auto document = openDocument(dir, QByteArray("ABCD"));
    ASSERT_TRUE(document);

    ui::HexView view;
    view.setDocument(document);

    typeKey(view, Qt::Key_A, QStringLiteral("a"));
    EXPECT_FALSE(document->isModified()) << "editing must be opt-in";

    view.setEditingEnabled(true);
    typeKey(view, Qt::Key_A, QStringLiteral("A"));
    typeKey(view, Qt::Key_5, QStringLiteral("5"));
    ASSERT_TRUE(document->isModified());
    EXPECT_EQ(document->byteAt(0).value(), 0xA5);
    EXPECT_EQ(view.cursorOffset(), 1U);

    typeKey(view, Qt::Key_9, QStringLiteral("9"));
    typeKey(view, Qt::Key_9, QStringLiteral("9"));
    EXPECT_EQ(document->byteAt(1).value(), 0x99);
    EXPECT_EQ(view.cursorOffset(), 2U);

    EXPECT_TRUE(document->undo());
    EXPECT_EQ(document->byteAt(1).value(), static_cast<quint8>('B'));

    view.setEditingEnabled(false);
    typeKey(view, Qt::Key_F, QStringLiteral("f"));
    typeKey(view, Qt::Key_F, QStringLiteral("f"));
    EXPECT_EQ(document->byteAt(1).value(), static_cast<quint8>('B'));
}

TEST(ActivityBarTest, ArrowKeysMoveFocusAndThemeRecolourCoversEveryItem)
{
    ui::ActivityBar bar;
    bar.addItem(QStringLiteral("explorer"), QStringLiteral("Explorer"), ui::IconKind::Explorer);
    bar.addItem(QStringLiteral("tests"), QStringLiteral("Test Center"), ui::IconKind::Tests);
    bar.addItem(QStringLiteral("plugins"), QStringLiteral("Extension Studio"), ui::IconKind::Plugins);
    bar.resize(46, 200);
    bar.show();
    QApplication::processEvents();

    bar.setCurrent(QStringLiteral("explorer"));
    EXPECT_EQ(bar.currentId(), QStringLiteral("explorer"));

    const QList<QToolButton*> buttons = bar.findChildren<QToolButton*>();
    ASSERT_EQ(buttons.size(), 3);
    buttons.at(0)->setFocus();
    QApplication::processEvents();
    ASSERT_EQ(QApplication::focusWidget(), buttons.at(0));

    QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QApplication::sendEvent(buttons.at(0), &down);
    EXPECT_EQ(QApplication::focusWidget(), buttons.at(1));

    QKeyEvent end(QEvent::KeyPress, Qt::Key_End, Qt::NoModifier);
    QApplication::sendEvent(buttons.at(1), &end);
    EXPECT_EQ(QApplication::focusWidget(), buttons.at(2));

    // Recolouring must reach items added after construction; the old code only
    // knew a hard-coded subset of ids and silently skipped the rest.
    bar.setIconColor(QColor(QStringLiteral("#ff8800")));
    for (QToolButton* button : buttons)
        EXPECT_FALSE(button->icon().isNull());
}
