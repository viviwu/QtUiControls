/**
* @file
* @brief RecordEditDialog 实现
* @author wuxw
*/

#include "view/record_edit_dialog.h"

#include "model/record_lifecycle.h"
#include "view/record_form_widget.h"

#include <QDateTime>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QShortcut>
#include <QShowEvent>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int kDialogWidth = 520;
constexpr int kMaxFormHeight = 460;

} // namespace

RecordEditDialog::RecordEditDialog(const RecordSchema &schema, Mode mode, QWidget *parent)
    : QDialog(parent)
    , m_schema(schema)
    , m_mode(mode)
{
    setObjectName(QStringLiteral("recordEditDialog"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setWindowModality(Qt::ApplicationModal);

    buildUi();
    updateHeader();
    updateActionState();

    setFixedWidth(kDialogWidth);
    adjustSize();
}

void RecordEditDialog::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("dialogCard"));
    m_card->setAttribute(Qt::WA_StyledBackground, true);
    rootLayout->addWidget(m_card);

    auto *cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(24, 20, 24, 18);
    cardLayout->setSpacing(12);

    // ------------------------------------------------------------------ 标题栏（可拖动）
    m_header = new QWidget(m_card);
    m_header->setObjectName(QStringLiteral("dialogHeader"));
    auto *headerLayout = new QHBoxLayout(m_header);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(8);

    m_titleLabel = new QLabel(m_header);
    m_titleLabel->setObjectName(QStringLiteral("formTitle"));
    m_modeChip = new QLabel(m_header);
    m_modeChip->setObjectName(QStringLiteral("modeChip"));
    m_dirtyLabel = new QLabel(QStringLiteral("● 未保存"), m_header);
    m_dirtyLabel->setObjectName(QStringLiteral("dirtyLabel"));
    m_dirtyLabel->hide();
    headerLayout->addWidget(m_titleLabel);
    headerLayout->addWidget(m_modeChip);
    headerLayout->addStretch(1);
    headerLayout->addWidget(m_dirtyLabel);
    cardLayout->addWidget(m_header);

    const QList<QWidget *> dragHandles{m_header, m_titleLabel, m_modeChip, m_dirtyLabel};
    for (QWidget *dragHandle : dragHandles)
        dragHandle->installEventFilter(this);

    m_subtitle = new QLabel(m_card);
    m_subtitle->setObjectName(QStringLiteral("formSubtitle"));
    m_subtitle->setWordWrap(true);
    cardLayout->addWidget(m_subtitle);

    // ------------------------------------------------------------------ 动态表单
    m_scroll = new QScrollArea(m_card);
    m_scroll->setObjectName(QStringLiteral("formScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scroll->viewport()->setAutoFillBackground(false);

    m_form = new RecordFormWidget;
    m_form->setAutoFillBackground(false);
    // 按字段级可见性呈现当前模式的表单：inCreate 控制新建表单，inEdit 控制编辑表单；
    // 可见但 editable=false 的字段以只读控件展示，不可输入
    m_form->setFields(m_schema.formFields(m_mode == Mode::Create));
    m_scroll->setWidget(m_form);
    m_form->ensurePolished();
    const int contentHeight = m_form->sizeHint().height();
    m_scroll->setFixedHeight(qBound(140, contentHeight + 6, kMaxFormHeight));
    cardLayout->addWidget(m_scroll, 1);

    // ------------------------------------------------------------------ 校验汇总提示
    m_errorLabel = new QLabel(m_card);
    m_errorLabel->setObjectName(QStringLiteral("dialogError"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();
    cardLayout->addWidget(m_errorLabel);

    // ------------------------------------------------------------------ 底部按钮
    auto *footerLayout = new QHBoxLayout;
    footerLayout->setContentsMargins(0, 4, 0, 0);
    footerLayout->setSpacing(8);

    m_deleteButton = new QPushButton(QStringLiteral("删除"), m_card);
    m_deleteButton->setObjectName(QStringLiteral("deleteButton"));
    m_deleteButton->setFixedHeight(38);
    m_deleteButton->setMinimumWidth(68);
    m_deleteButton->setCursor(Qt::PointingHandCursor);
    m_deleteButton->setAutoDefault(false);

    m_cancelButton = new QPushButton(QStringLiteral("取消"), m_card);
    m_cancelButton->setObjectName(QStringLiteral("cancelButton"));
    m_cancelButton->setFixedHeight(38);
    m_cancelButton->setMinimumWidth(78);
    m_cancelButton->setCursor(Qt::PointingHandCursor);
    m_cancelButton->setAutoDefault(false);

    m_saveButton = new QPushButton(QStringLiteral("保存"), m_card);
    m_saveButton->setObjectName(QStringLiteral("saveButton"));
    m_saveButton->setFixedHeight(38);
    m_saveButton->setMinimumWidth(88);
    m_saveButton->setCursor(Qt::PointingHandCursor);
    m_saveButton->setDefault(true);
    m_saveButton->setAutoDefault(true);

    footerLayout->addWidget(m_deleteButton);
    footerLayout->addStretch(1);
    footerLayout->addWidget(m_cancelButton);
    footerLayout->addWidget(m_saveButton);
    cardLayout->addLayout(footerLayout);

    connect(m_saveButton, &QPushButton::clicked, this, &RecordEditDialog::accept);
    connect(m_cancelButton, &QPushButton::clicked, this, &RecordEditDialog::reject);
    connect(m_deleteButton, &QPushButton::clicked, this, &RecordEditDialog::deleteRequested);
    connect(m_form, &RecordFormWidget::valueChanged, this, &RecordEditDialog::onFormValueChanged);

    auto *saveShortcut = new QShortcut(QKeySequence::Save, this);
    connect(saveShortcut, &QShortcut::activated, this, &RecordEditDialog::accept);
}

void RecordEditDialog::repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QString RecordEditDialog::recordMetaText(const QJsonObject &record) const
{
    const Field *pk = m_schema.primaryKeyField();
    QString text = QStringLiteral("%1 #%2")
                       .arg(pk ? pk->name : QStringLiteral("ID"),
                            QString::number(RecordLifecycle::primaryKeyOf(m_schema, record)));
    const Field *updatedField = m_schema.autoFillField(AutoFill::UpdatedAt);
    if (updatedField) {
        const QDateTime updated = QDateTime::fromString(record.value(updatedField->key).toString(), Qt::ISODate);
        if (updated.isValid())
            text += QStringLiteral(" · 最近更新 %1").arg(updated.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    }
    return text;
}

void RecordEditDialog::updateHeader()
{
    const QString label = m_schema.labelOrDefault();
    if (m_mode == Mode::Create) {
        m_titleLabel->setText(QStringLiteral("新建%1").arg(label));
        m_modeChip->setText(QStringLiteral("新建"));
        m_modeChip->setProperty("mode", QStringLiteral("create"));
        m_subtitle->setText(QStringLiteral("填写字段后点击保存，主键与时间戳字段会自动生成。"));
        m_deleteButton->hide();
    } else {
        if (m_readOnlyView) {
            m_titleLabel->setText(QStringLiteral("查看%1").arg(label));
            m_modeChip->setText(QStringLiteral("只读"));
            m_modeChip->setProperty("mode", QStringLiteral("empty"));
            m_subtitle->setText(recordMetaText(m_record));
            m_deleteButton->hide();
        } else {
            m_titleLabel->setText(QStringLiteral("编辑%1").arg(label));
            m_modeChip->setText(QStringLiteral("编辑"));
            m_modeChip->setProperty("mode", QStringLiteral("edit"));
            m_subtitle->setText(recordMetaText(m_record));
            m_deleteButton->setVisible(m_deleteVisible);
        }
    }
    setWindowTitle(m_titleLabel->text());
    repolish(m_modeChip);
}

void RecordEditDialog::updateActionState()
{
    m_saveButton->setEnabled(m_mode == Mode::Create || m_dirty);
    m_dirtyLabel->setVisible(m_dirty);
}

void RecordEditDialog::setDeleteVisible(bool visible)
{
    m_deleteVisible = visible;
    updateHeader();
}

void RecordEditDialog::setReadOnlyView(bool readOnly)
{
    m_readOnlyView = readOnly;
    updateHeader();
}

void RecordEditDialog::showError(const QString &message)
{
    m_errorMessage = message;
    m_errorLabel->setText(message);
    m_errorLabel->show();
    if (QLayout *dialogLayout = layout())
        dialogLayout->activate();
}

void RecordEditDialog::clearError()
{
    m_errorMessage.clear();
    if (!m_errorLabel->isHidden()) {
        m_errorLabel->clear();
        m_errorLabel->hide();
    }
}

void RecordEditDialog::onFormValueChanged(const QString &key)
{
    Q_UNUSED(key);
    if (m_loading)
        return;
    clearError();
    if (!m_dirty) {
        m_dirty = true;
        updateActionState();
    }
}

void RecordEditDialog::setRecord(const QJsonObject &record)
{
    m_record = record;
    m_loading = true;
    m_form->setValues(record);
    m_loading = false;
    m_dirty = false;
    clearError();
    updateHeader();
    updateActionState();
}

QJsonObject RecordEditDialog::values() const
{
    // 编辑模式：以原记录为底，仅用表单字段覆盖，保证隐藏字段 / 只读字段原值不丢失
    QJsonObject result = (m_mode == Mode::Edit) ? m_record : QJsonObject();
    const QJsonObject formValues = m_form->values();
    for (auto it = formValues.constBegin(); it != formValues.constEnd(); ++it)
        result.insert(it.key(), it.value());
    return result;
}

QString RecordEditDialog::firstInvalidFieldKey() const
{
    return m_form->firstInvalidFieldKey();
}

QWidget *RecordEditDialog::editor(const QString &key) const
{
    return m_form->editor(key);
}

void RecordEditDialog::focusFirstEditor()
{
    for (const Field &field : m_form->fields()) {
        QWidget *widget = m_form->editor(field.key);
        if (widget && widget->isEnabled()) {
            widget->setFocus(Qt::OtherFocusReason);
            break;
        }
    }
}

void RecordEditDialog::accept()
{
    if (!m_form->validate()) {
        const QString key = m_form->firstInvalidFieldKey();
        if (QWidget *widget = m_form->editor(key))
            m_scroll->ensureWidgetVisible(widget, 0, 24);
        showError(QStringLiteral("请先修正表单中标红的字段"));
        return;
    }
    clearError();
    QDialog::accept();
}

void RecordEditDialog::reject()
{
    if (!confirmDiscard())
        return;
    QDialog::reject();
}

bool RecordEditDialog::confirmDiscard()
{
    if (!m_dirty || !m_confirmationsEnabled)
        return true;

    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("未保存的更改"));
    box.setIcon(QMessageBox::Question);
    box.setText(QStringLiteral("当前表单有未保存的更改"));
    box.setInformativeText(QStringLiteral("关闭弹窗将丢失这些修改，确定要放弃吗？"));
    QPushButton *discardButton = box.addButton(QStringLiteral("放弃更改"), QMessageBox::DestructiveRole);
    QPushButton *keepButton = box.addButton(QStringLiteral("继续编辑"), QMessageBox::RejectRole);
    box.setDefaultButton(keepButton);
    box.exec();
    return box.clickedButton() == discardButton;
}

void RecordEditDialog::showEvent(QShowEvent *event)
{
    if (!m_positioned) {
        m_positioned = true;
        adjustSize();
        const QRect anchor = parentWidget() ? parentWidget()->window()->frameGeometry() : QRect();
        QPoint center;
        if (anchor.isValid()) {
            center = anchor.center();
        } else if (QScreen *currentScreen = screen()) {
            center = currentScreen->availableGeometry().center();
        }
        if (!center.isNull())
            move(center - QPoint(width() / 2, height() / 2));
    }
    QDialog::showEvent(event);
    QTimer::singleShot(0, this, [this]() { focusFirstEditor(); });
}

bool RecordEditDialog::eventFilter(QObject *watched, QEvent *event)
{
    const bool isHeaderPart = watched == m_header || watched == m_titleLabel
        || watched == m_modeChip || watched == m_dirtyLabel;
    if (!isHeaderPart)
        return QDialog::eventFilter(watched, event);

    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            m_dragging = true;
            m_dragOffset = mouseEvent->globalPosition().toPoint() - pos();
            return true;
        }
        break;
    }
    case QEvent::MouseMove: {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (m_dragging) {
            move(mouseEvent->globalPosition().toPoint() - m_dragOffset);
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease:
        if (m_dragging) {
            m_dragging = false;
            return true;
        }
        break;
    default:
        break;
    }
    return QDialog::eventFilter(watched, event);
}
