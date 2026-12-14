#ifndef BUTTON_BACKWARD_H
#define BUTTON_BACKWARD_H

#include <QObject>
#include <QTimer>
#include <vector>

class MapWidget3D;
class QToolButton;


class BottomReturn : public QObject
{
    Q_OBJECT

public:
    // back / forward : boutons de l'IconBar (peuvent être nullptr).
    BottomReturn(MapWidget3D *map, QToolButton *back, QToolButton *forward,
                 QObject *parent = nullptr);

    bool canGoBack() const;
    bool canGoForward() const;

public slots:
    void goBack();       // revient à la vue précédente
    void goForward();    // refait la vue annulée

private slots:
    void onViewChanged();   // relancé à chaque mouvement : on attend la fin du geste
    void recordView();      // enregistre la vue courante dans l'historique

private:
    struct ViewSnapshot {
        double lat = 0.0, lon = 0.0;
        double zoom = 0.0, bearing = 0.0, tilt = 0.0;
        bool operator==(const ViewSnapshot &o) const;
    };

    ViewSnapshot currentView() const;
    void restore(const ViewSnapshot &v);
    void updateButtons();

    static constexpr int MaxHistory = 100;

    MapWidget3D   *m_map = nullptr;
    QToolButton *m_back = nullptr;
    QToolButton *m_forward = nullptr;

    QTimer m_debounce;                  // une molette ou un drag = une seule entrée
    std::vector<ViewSnapshot> m_history;
    int  m_index = -1;                  // position courante dans m_history
    bool m_restoring = false;           // true pendant un retour : on n'enregistre pas
};

#endif // BOTTOM_BACKWARD_H
