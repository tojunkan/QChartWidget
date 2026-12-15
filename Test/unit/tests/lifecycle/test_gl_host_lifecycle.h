#pragma once

#include <QObject>

class TestGlHostLifecycle : public QObject
{
    Q_OBJECT
private slots:
    void projectionReplacedWithPendingGLFrame();
    void glHostDestroyedWithWidget();
    void parentAndMemberDoubleOwnership();
    void switchBackendWithPendingFrame();
};
