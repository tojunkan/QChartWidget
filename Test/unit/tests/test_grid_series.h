#pragma once

#include <QObject>

class TestGridSeries : public QObject
{
    Q_OBJECT
private slots:
    void waitsForProjection();
    void twoDimensionalFamilies();
    void faceLineMidpoints();
    void boxFallback();
    void latticeCount();
};
