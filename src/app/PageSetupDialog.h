#pragma once

#include "editor/Printing.h"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QRadioButton;
class PagePreview;

// File > Page Setup (PN: IDD_PAGESETUP). Paper size, printer, orientation,
// margins, header and footer (each with PN's field menu: %f, %d, %D, %T,
// %c, %t, %u, %p, %P) and a small preview of the page. The same dialog on
// every platform: the native page setup dialogs have no header/footer.
// PN's "Printer..." button is a printer combo here.
class PageSetupDialog : public QDialog {
    Q_OBJECT
public:
    explicit PageSetupDialog(const Printing::PageSetup &setup, QWidget *parent = nullptr);

    Printing::PageSetup setup() const;

    // The field menu of a header/footer box (for tests).
    static QList<QPair<QString, QString>> fields();   // (menu text, code)

private:
    void updatePreview();

    QComboBox *m_paper;
    QComboBox *m_printer;
    QRadioButton *m_portrait;
    QRadioButton *m_landscape;
    QDoubleSpinBox *m_left;
    QDoubleSpinBox *m_right;
    QDoubleSpinBox *m_top;
    QDoubleSpinBox *m_bottom;
    QLineEdit *m_header;
    QLineEdit *m_footer;
    PagePreview *m_preview;
    bool m_inches = false;
};
