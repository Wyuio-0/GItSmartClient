#ifndef BACKGROUND_DIALOG_H
#define BACKGROUND_DIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
class QLineEdit;
class QSlider;
class QComboBox;
class QLabel;
QT_END_NAMESPACE

// 背景设置对话框：用自定义图片作为窗口背景（参考 VSCode background 扩展的处理方式）。
class BackgroundDialog : public QDialog
{
    Q_OBJECT
public:
    explicit BackgroundDialog(QWidget *parent = nullptr);

private:
    void chooseImage();
    void applyAndAccept();
    void clearBackground();
    void updatePreview();

    QLineEdit *m_editPath;
    QSlider *m_sliderOpacity;
    QComboBox *m_comboFit;
    QLabel *m_labelPreview;
    QLabel *m_labelOpacityValue;
};

#endif // BACKGROUND_DIALOG_H
