// test_test_support_gl.h —— support 自测：GL 上下文/FBO/program/host 探针
#pragma once

#include <QObject>

class TestSupportGL : public QObject
{
    Q_OBJECT
private slots:
    void glContext();
    void fboReadback();
    void programProbe();
    void glError();
    void glHostProbe();
    void hostLayout();
};
