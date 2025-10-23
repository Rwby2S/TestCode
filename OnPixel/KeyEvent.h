#pragma once
#include <QKeyEvent>
#include <QObject>
#include <QDebug>

// 全局键盘事件接收器
class KeyEventFilter : public QObject
{
    Q_OBJECT

public:
    KeyEventFilter(QObject* parent = nullptr) :
        QObject(parent) {}

signals:
    void shortcutTriggered(const QString& action); // 用 action 字符串标识不同快捷键

protected:
    bool eventFilter(QObject* obj, QEvent* event) override
    {
        if (event->type() == QEvent::KeyPress)
        {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);

            if (keyEvent->key() == Qt::Key_P && keyEvent->modifiers() & Qt::ControlModifier)
            {
                emit shortcutTriggered("prev");
                return true; // 吞掉事件，防止传递下去（可选）
            }

            if (keyEvent->key() == Qt::Key_N && keyEvent->modifiers() & Qt::ControlModifier)
            {
                emit shortcutTriggered("next");
                return true; // 吞掉事件，防止传递下去（可选）
            }
        }
        return QObject::eventFilter(obj, event);
    }
};
