#pragma once

#include <QDialog>

class BVSelectionRayon : public QDialog
{
    Q_OBJECT

public:
    explicit BVSelectionRayon(QWidget* parent = nullptr);

signals:
    void selectionRequested(double radiusMetres);
};
