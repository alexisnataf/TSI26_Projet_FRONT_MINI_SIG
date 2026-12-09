/* #ifndef SYMBOLOGYPANEL_H
#define SYMBOLOGYPANEL_H

#include <QWidget>
#include <QComboBox>
#include <QGroupBox>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QColor>
#include <QDoubleSpinBox>
#include <QButtonGroup>

class SymbologyPanel : public QWidget {
    Q_OBJECT

public:
    explicit SymbologyPanel(QWidget *parent = nullptr);
    void layerChoice(const QStringList &names);

signals :
    void symbologyApply(int layerIndex, bool fillEnabled, const QColor &fillColor, bool borderEnabled, bool borderSizeValue);

private slots:    
    void colorFill();
    void borderSize();

private:
    QGroupBox *layerChoiceGBox;
    QGroupBox *bordersizeGBox;
    QGroupBox *colorFillGBox;

    QComboBox *layerComboBox;

    QButtonGroup *colorfillBGrp;

    QList <QColor> paletteColor;

    QColor currentFillColor;

    QDoubleSpinBox *sizeValue;

    QDialogButtonBox *dialogButtonBox;
};


#endif
 */
