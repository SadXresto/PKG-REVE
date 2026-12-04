#pragma once

#include "ui/Icons.h"

#include <QHash>
#include <QList>
#include <QWidget>

class QButtonGroup;
class QToolButton;
class QVBoxLayout;

namespace pkg::ui {

/// Vertical icon rail. Buttons are focusable and can be moved through with the
/// arrow keys, so the rail is usable without a pointer; the icon kind is kept
/// per item so a theme change recolours every icon, including items added after
/// construction.
class ActivityBar : public QWidget {
    Q_OBJECT

public:
    explicit ActivityBar(QWidget* parent = nullptr);

    void addItem(const QString& id, const QString& label, IconKind kind, bool checkable = true);
    void addStretch();
    void setCurrent(const QString& id);
    [[nodiscard]] QString currentId() const;
    void setIconColor(const QColor& color);

signals:
    void activated(const QString& id);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QVBoxLayout* m_layout = nullptr;
    QButtonGroup* m_group = nullptr;
    QHash<QString, QToolButton*> m_buttons;
    QHash<QString, IconKind> m_kinds;
    QList<QToolButton*> m_order;
    QColor m_iconColor;
};

}  // namespace pkg::ui
