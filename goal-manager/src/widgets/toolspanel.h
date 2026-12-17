#pragma once

#include <QWidget>

class QFrame;
class QLabel;
class QPropertyAnimation;
class QStackedWidget;

// Выдвижная панель справа поверх содержимого: затемнение и карточка с раздел.
class ToolsPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ToolsPanel(QWidget *parent);

    void addPage(const QString &title, QWidget *page);
    void openPage(int index);
    void closePanel();
    bool isOpen() const { return m_open; }

signals:
    void closed();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void slideTo(int x);
    int cardWidth() const;

    QFrame *m_card = nullptr;
    QLabel *m_title = nullptr;
    QStackedWidget *m_stack = nullptr;
    QPropertyAnimation *m_animation = nullptr;
    bool m_open = false;
};
