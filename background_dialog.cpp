#include "background_dialog.h"
#include "deco_bg.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

BackgroundDialog::BackgroundDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("背景设置"));
    resize(520, 460);

    auto *root = new QVBoxLayout(this);

    auto *hint = new QLabel(
        QStringLiteral("选择一张本地图片作为窗口背景。半透明面板会透出图片，"
                       "可调节不透明度与填充方式（参考 VSCode 背景扩展）。"),
        this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *form = new QFormLayout();
    form->setSpacing(10);

    // 图片路径 + 浏览按钮
    m_editPath = new QLineEdit(this);
    m_editPath->setPlaceholderText(QStringLiteral("未选择图片（使用默认装饰背景）"));
    m_editPath->setText(DecoBg::configImagePath());
    auto *btnBrowse = new QPushButton(QStringLiteral("浏览…"), this);
    auto *pathRow = new QHBoxLayout();
    pathRow->addWidget(m_editPath, 1);
    pathRow->addWidget(btnBrowse);
    auto *pathWrap = new QWidget(this);
    pathWrap->setLayout(pathRow);
    pathRow->setContentsMargins(0, 0, 0, 0);
    form->addRow(QStringLiteral("背景图片"), pathWrap);

    // 不透明度滑块 0.05 ~ 1.0
    m_sliderOpacity = new QSlider(Qt::Horizontal, this);
    m_sliderOpacity->setRange(5, 100);
    m_sliderOpacity->setValue(int(DecoBg::configOpacity() * 100));
    m_labelOpacityValue = new QLabel(this);
    auto *opRow = new QHBoxLayout();
    opRow->addWidget(m_sliderOpacity, 1);
    opRow->addWidget(m_labelOpacityValue);
    auto *opWrap = new QWidget(this);
    opWrap->setLayout(opRow);
    opRow->setContentsMargins(0, 0, 0, 0);
    form->addRow(QStringLiteral("不透明度"), opWrap);

    // 填充方式
    m_comboFit = new QComboBox(this);
    m_comboFit->addItem(QStringLiteral("填满 (Cover)"), int(DecoBg::FitMode::Cover));
    m_comboFit->addItem(QStringLiteral("适应 (Contain)"), int(DecoBg::FitMode::Contain));
    m_comboFit->addItem(QStringLiteral("平铺 (Tile)"), int(DecoBg::FitMode::Tile));
    m_comboFit->setCurrentIndex(int(DecoBg::configFit()));
    form->addRow(QStringLiteral("填充方式"), m_comboFit);

    root->addLayout(form);

    // 预览
    m_labelPreview = new QLabel(this);
    m_labelPreview->setMinimumHeight(160);
    m_labelPreview->setAlignment(Qt::AlignCenter);
    m_labelPreview->setStyleSheet(QStringLiteral(
        "border:1px solid #d6dce5; border-radius:8px; background:#f3f5f9; color:#9aa4b2;"));
    root->addWidget(m_labelPreview, 1);

    // 底部按钮
    auto *btnClear = new QPushButton(QStringLiteral("恢复默认"), this);
    auto *btnCancel = new QPushButton(QStringLiteral("取消"), this);
    auto *btnApply = new QPushButton(QStringLiteral("应用"), this);
    btnApply->setDefault(true);
    auto *btnRow = new QHBoxLayout();
    btnRow->addWidget(btnClear);
    btnRow->addStretch(1);
    btnRow->addWidget(btnCancel);
    btnRow->addWidget(btnApply);
    root->addLayout(btnRow);

    connect(btnBrowse, &QPushButton::clicked, this, &BackgroundDialog::chooseImage);
    connect(btnApply, &QPushButton::clicked, this, &BackgroundDialog::applyAndAccept);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnClear, &QPushButton::clicked, this, &BackgroundDialog::clearBackground);
    connect(m_editPath, &QLineEdit::textChanged, this, &BackgroundDialog::updatePreview);
    connect(m_sliderOpacity, &QSlider::valueChanged, this, &BackgroundDialog::updatePreview);

    updatePreview();
}

void BackgroundDialog::chooseImage()
{
    const QString file = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择背景图片"), m_editPath->text(),
        QStringLiteral("图片文件 (*.png *.jpg *.jpeg *.bmp *.webp);;所有文件 (*.*)"));
    if (!file.isEmpty()) {
        m_editPath->setText(file);
    }
}

void BackgroundDialog::updatePreview()
{
    m_labelOpacityValue->setText(QStringLiteral("%1%").arg(m_sliderOpacity->value()));

    const QString path = m_editPath->text().trimmed();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        m_labelPreview->setPixmap(QPixmap());
        m_labelPreview->setText(QStringLiteral("（默认装饰背景）"));
        return;
    }
    QPixmap pm(path);
    if (pm.isNull()) {
        m_labelPreview->setPixmap(QPixmap());
        m_labelPreview->setText(QStringLiteral("无法加载该图片"));
        return;
    }
    m_labelPreview->setText(QString());
    m_labelPreview->setPixmap(pm.scaled(m_labelPreview->size(),
                                        Qt::KeepAspectRatio,
                                        Qt::SmoothTransformation));
}

void BackgroundDialog::applyAndAccept()
{
    const QString path = m_editPath->text().trimmed();
    const qreal opacity = m_sliderOpacity->value() / 100.0;
    const auto fit = static_cast<DecoBg::FitMode>(
        m_comboFit->currentData().toInt());
    DecoBg::saveConfig(path, opacity, fit);
    accept();
}

void BackgroundDialog::clearBackground()
{
    m_editPath->clear();
    DecoBg::saveConfig(QString(), m_sliderOpacity->value() / 100.0,
                       static_cast<DecoBg::FitMode>(m_comboFit->currentData().toInt()));
    accept();
}
