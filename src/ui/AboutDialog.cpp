/**
 * SPDX-License-Identifier: Apache-2.0
 * @file AboutDialog.cpp
 * @brief Implementation of the About dialog.
 */
#include "ui/AboutDialog.hpp"

#include "core/BuildInfo.hpp"
#include "ui/UiResources.hpp"

#include <QDialogButtonBox>
#include <QFile>
#include <QLabel>
#include <QPlainTextEdit>
#include <QVBoxLayout>

namespace trimark::ui {

namespace {

constexpr auto kNoticesResource = ":/licenses/THIRD_PARTY_NOTICES.md";

[[nodiscard]] QString readNotices()
{
    ensureUiResources();
    QFile file(QString::fromLatin1(kNoticesResource));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

} // namespace

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("About TriMark"));

    auto* layout = new QVBoxLayout(this);

    auto* title = new QLabel(tr("<h2>TriMark</h2>"), this);
    title->setObjectName(QStringLiteral("aboutTitleLabel"));
    layout->addWidget(title);

    auto* versions = new QLabel(this);
    versions->setObjectName(QStringLiteral("aboutVersionsLabel"));
    versions->setTextInteractionFlags(Qt::TextSelectableByMouse);
    versions->setText(tr("TriMark %1\nQt %2\ncmark-gfm %3")
                          .arg(core::applicationVersion(), core::qtRuntimeVersion(),
                               core::cmarkGfmVersion()));
    layout->addWidget(versions);

    auto* noticesLabel = new QLabel(tr("Third-party notices"), this);
    layout->addWidget(noticesLabel);

    auto* notices = new QPlainTextEdit(this);
    notices->setObjectName(QStringLiteral("aboutNotices"));
    notices->setReadOnly(true);
    notices->setPlainText(readNotices());
    layout->addWidget(notices);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
    layout->addWidget(buttons);

    resize(560, 480);
}

AboutDialog::~AboutDialog() = default;

QString AboutDialog::noticesText() const
{
    const auto* notices = findChild<QPlainTextEdit*>(QStringLiteral("aboutNotices"));
    return notices != nullptr ? notices->toPlainText() : QString();
}

} // namespace trimark::ui
