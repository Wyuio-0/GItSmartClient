#ifndef DECO_BG_H
#define DECO_BG_H

#include <QWidget>

class DecoBg : public QWidget
{
    Q_OBJECT
public:
    explicit DecoBg(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *) override;
    bool eventFilter(QObject *obj, QEvent *ev) override;

public:
    void attachTo(QWidget *page);
};

#endif // DECO_BG_H
