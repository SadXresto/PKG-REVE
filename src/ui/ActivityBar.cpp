#include "ui/ActivityBar.h"

#include <QButtonGroup>
#include <QEvent>
#include <QKeyEvent>
#include <QToolButton>
#include <QVBoxLayout>

namespace pkg::ui {

ActivityBar::ActivityBar(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("activityBar"));
    setFixedWidth(46);
    setFocusPolicy(Qt::NoFocus);
    setAccessibleName(QStringLiteral("Activity bar"));
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 4, 0, 4);
    m_layout->setSpacing(2);
    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);
}

void ActivityBar::addItem(const QString& id, const QString& label, IconKind kind, bool checkable)
{
    auto* button = new QToolButton(this);
    button->setObjectName(QStringLiteral("activityButton"));
    button->setToolTip(label);
    button->setAccessibleName(label);
    button->setAccessibleDescription(
        QStringLiteral("%1. Use the arrow keys to move between activities.").arg(label));
    button->setCheckable(checkable);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::StrongFocus);
    button->setCursor(Qt::PointingHandCursor);
    button->setIconSize(QSize(20, 20));
    button->setFixedSize(44, 40);
    button->setIcon(makeIcon(kind, m_iconColor, 20));
    button->installEventFilter(this);
    connect(button, &QToolButton::clicked, this, [this, id]() {
        emit activated(id);
    });
    m_buttons.insert(id, button);
    m_kinds.insert(id, kind);
    m_order.append(button);
    if (checkable)
        m_group->addButton(button);
    m_layout->addWidget(button);
}

void ActivityBar::addStretch()
{
    m_layout->addStretch(1);
}

void ActivityBar::setCurrent(const QString& id)
{
    const auto it = m_buttons.constFind(id);
    if (it != m_buttons.constEnd() && it.value()->isCheckable())
        it.value()->setChecked(true);
}

QString ActivityBar::currentId() const
{
    const auto* checked = m_group->checkedButton();
    for (auto it = m_buttons.constBegin(); it != m_buttons.constEnd(); ++it) {
        if (it.value() == checked)
            return it.key();
    }
    return {};
}

void ActivityBar::setIconColor(const QColor& color)
{
    m_iconColor = color;
    for (auto it = m_buttons.begin(); it != m_buttons.end(); ++it) {
        const auto kind = m_kinds.constFind(it.key());
        if (kind != m_kinds.constEnd())
            it.value()->setIcon(makeIcon(kind.value(), color, 20));
    }
}

bool ActivityBar::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::KeyPress)
        return QWidget::eventFilter(watched, event);

    auto* button = qobject_cast<QToolButton*>(watched);
    const int index = button != nullptr ? m_order.indexOf(button) : -1;
    if (index < 0 || m_order.isEmpty())
        return QWidget::eventFilter(watched, event);

    auto* keyEvent = static_cast<QKeyEvent*>(event);
    const int count = static_cast<int>(m_order.size());
    int target = -1;
    switch (keyEvent->key()) {
    case Qt::Key_Down:
        target = (index + 1) % count;
        break;
    case Qt::Key_Up:
        target = (index + count - 1) % count;
        break;
    case Qt::Key_Home:
        target = 0;
        break;
    case Qt::Key_End:
        target = count - 1;
        break;
    default:
        return QWidget::eventFilter(watched, event);
    }
    m_order.at(target)->setFocus(Qt::ShortcutFocusReason);
    return true;
}

}  // namespace pkg::ui
