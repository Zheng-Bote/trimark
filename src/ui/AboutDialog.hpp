/**
 * SPDX-License-Identifier: Apache-2.0
 * @file AboutDialog.hpp
 * @brief About dialog: versions and third-party licence notices.
 */
#pragma once

#include <QDialog>
#include <QString>

namespace trimark::ui {

/**
 * @brief Shows the TriMark, Qt and cmark-gfm versions and the bundled notices.
 *
 * The notices are the `resources/licenses/THIRD_PARTY_NOTICES.md` file embedded
 * as a Qt resource of this library.
 */
class AboutDialog final : public QDialog {
    Q_OBJECT

public:
    explicit AboutDialog(QWidget* parent = nullptr);
    ~AboutDialog() override;

    /** @brief Text shown in the read-only notices view. */
    [[nodiscard]] QString noticesText() const;
};

} // namespace trimark::ui
