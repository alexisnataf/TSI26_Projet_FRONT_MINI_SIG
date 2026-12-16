#include "theme.h"

#include <QApplication>
#include <QBoxLayout>
#include <QDebug>
#include <QFile>
#include <QIcon>
#include <QMainWindow>
#include <QPalette>
#include <QSettings>
#include <QToolButton>

namespace {

const char* const kSettingsKey = "theme";
bool g_dark = false;

// Couleurs de base, pour ce que la feuille de style ne couvre pas : dessins faits avec
// palette() (poignées de redimensionnement, noms des couches), texte indicatif des champs…
QPalette makePalette(bool dark)
{
    const QColor window(dark ? "#1e1f26" : "#f4f5f7");
    const QColor panel(dark ? "#262833" : "#ffffff");
    const QColor text(dark ? "#e4e6eb" : "#1f2328");
    const QColor softText(dark ? "#9aa0ad" : "#5f6672");
    const QColor disabledText(dark ? "#6f7585" : "#8b919c");

    QPalette p(panel, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::Base, panel);
    p.setColor(QPalette::AlternateBase, window);
    p.setColor(QPalette::ToolTipBase, panel);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::PlaceholderText, softText);
    p.setColor(QPalette::Dark, softText);
    p.setColor(QPalette::Highlight, QColor(dark ? "#2f6fe4" : "#1a73e8"));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor(dark ? "#4f8cff" : "#1a73e8"));
    for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, disabledText);
    return p;
}

void apply(bool dark)
{
    const QString path = dark ? QStringLiteral(":/styles/sombre.qss")
                              : QStringLiteral(":/styles/clair.qss");
    QFile qss(path);
    if (!qss.open(QFile::ReadOnly | QFile::Text)) {
        qWarning() << "Feuille de style introuvable :" << path;
        return;
    }
    g_dark = dark;
    QApplication::setPalette(makePalette(dark));
    qApp->setStyleSheet(QString::fromUtf8(qss.readAll()));
}

// Le bouton montre le thème que l'on obtient en cliquant : soleil en sombre, lune en clair
void updateButton(QToolButton* button)
{
    button->setIcon(QIcon(g_dark ? QStringLiteral(":/styles/icons/soleil.svg")
                                 : QStringLiteral(":/styles/icons/lune.svg")));
    const QString text = g_dark ? QStringLiteral("Passer au thème clair")
                                : QStringLiteral("Passer au thème sombre");
    button->setToolTip(text);
    button->setAccessibleName(text);
}

}  // namespace

namespace theme {

void init()
{
    // Même rendu de base sous Linux, Windows et macOS : les feuilles de style s'appuient dessus
    QApplication::setStyle(QStringLiteral("Fusion"));

    QString name = qEnvironmentVariable("TSI26_THEME");
    if (!name.isEmpty() && name != QLatin1String("clair") && name != QLatin1String("sombre")) {
        qWarning() << "Thème inconnu :" << name << "(attendu : clair ou sombre)";
        name.clear();
    }
    if (name.isEmpty())
        name = QSettings("TSI26", "MiniSIG").value(kSettingsKey).toString();
    apply(name == QLatin1String("sombre"));
}

bool isDark()
{
    return g_dark;
}

void setDark(bool dark)
{
    if (dark == g_dark) return;
    apply(dark);
    QSettings("TSI26", "MiniSIG").setValue(kSettingsKey, g_dark ? "sombre" : "clair");
}

void addToggleButton(QMainWindow* window)
{
    // Ligne du haut dessinée dans mainwindow.ui : barre d'icônes, puis 2D et 3D
    auto* row = window ? window->findChild<QHBoxLayout*>(QStringLiteral("horizontalLayout_2")) : nullptr;
    if (!row) {
        qWarning() << "Bouton de thème : barre supérieure introuvable";
        return;
    }
    auto* button = new QToolButton(window);
    button->setObjectName(QStringLiteral("themeButton"));
    button->setIconSize(QSize(20, 20));
    button->setCursor(Qt::PointingHandCursor);
    updateButton(button);
    QObject::connect(button, &QToolButton::clicked, button, [button] {
        setDark(!isDark());
        updateButton(button);
    });
    row->addWidget(button);
}

}  // namespace theme
