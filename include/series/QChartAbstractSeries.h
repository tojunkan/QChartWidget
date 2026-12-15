#ifndef QCHARTABSTRACTSERIES_H
#define QCHARTABSTRACTSERIES_H
#include <QObject>
#include "ChartDimension.h"
#include <QString>
#include <QColor>
#include <QRectF>
#include "QChartSegment.h"
#include <optional>
#include <functional>
#include <memory>
#include <QPointer>

class QChartAbstractSeries : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
    Q_PROPERTY(bool visible READ isVisible WRITE setVisible NOTIFY visibleChanged)
    Q_PROPERTY(qreal opacity READ opacity WRITE setOpacity NOTIFY opacityChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)

private:
    const ChartDimension m_defaultDimension;
    mutable QChartSegment m_cache;
    mutable bool m_dirty = true;
    mutable bool m_collecting = false;
    mutable bool m_fetching = false;
    mutable bool m_dataDirty = false;
    std::shared_ptr<std::function<void()>> m_fetch;
    QMetaObject::Connection m_sourceDestroyed;
    void fetchData() const;

public:
    virtual bool supportsDimension(ChartDimension d) const { return d == m_defaultDimension; }
    // Value return keeps acquired storage alive even if this Series is removed.
    QChartSegment snapshot() const;
    bool hasDataProvider() const { return bool(m_fetch); }
    void invalidateData();
    explicit QChartAbstractSeries(ChartDimension dimension, const QString& name = {}, QObject* parent = nullptr);
    virtual ~QChartAbstractSeries() = default;

    virtual int count() const = 0;

    QString name() const { return m_name; }
    void setName(const QString& n);
    bool isVisible() const { return m_visible; }
    void setVisible(bool v);
    qreal opacity() const { return m_opacity; }
    void setOpacity(qreal o);

    QColor color() const { return m_colorOverride.value_or(m_themeColor); }

    void setColor(const QColor& c) {
        if (m_colorOverride && *m_colorOverride == c) return;
        m_colorOverride = c;
        emit colorChanged();
    }

    void setThemeColor(const QColor& c) {
        m_themeColor = c;
        if (!m_colorOverride) emit colorChanged();
    }

    void clearColor() {
        if (!m_colorOverride) return;
        m_colorOverride.reset();
        emit colorChanged();
    }

    std::optional<QColor> colorOverride() const { return m_colorOverride; }

signals:
    void invalidated();
    void nameChanged(const QString&);
    void visibleChanged();
    void opacityChanged();
    void colorChanged();
    void dataChanged();

protected:
    // The destination belongs to the Series. Fetching never emits dataChanged:
    // invalidation already requested a frame, publishing must not request another.
    template<class T>
    void bindData(QVector<T>& destination, std::function<QVector<T>()> provider,
                  const QObject* context)
    {
        if (context && context->thread() != thread()) {
            qWarning("Data provider context must be on the Series thread");
            return;
        }
        resetProvider();
        destination.clear();
        if (provider) {
            m_fetch = std::make_shared<std::function<void()>>(
                [this, &destination, read = std::move(provider)] {
                    QPointer<QChartAbstractSeries> guard(this);
                    const auto* active = m_fetch.get();
                    auto result = read();
                    // The callback may replace itself, reset the data or destroy the Series.
                    if (guard && active == m_fetch.get()) destination = std::move(result);
                });
            if (context && context != this) {
                m_sourceDestroyed = connect(context, &QObject::destroyed, this,
                    [this, &destination] {
                        resetProvider();
                        destination.clear();
                        emit dataChanged();
                    });
            }
            m_dataDirty = true;
        }
        emit dataChanged();
    }
    void resetProvider();
    bool canEditData() const;
    template<class T>
    const QVector<T>& readData(const QVector<T>& values) const
    {
        if (!m_dataDirty || m_collecting || m_fetching) return values;
        QPointer<const QChartAbstractSeries> guard(this);
        fetchData();
        static const QVector<T> empty;
        return guard ? values : empty;
    }
    virtual void collectPrimitives(QChartSegment& seg) const = 0;
    void invalidate();
    QString m_name;
    bool m_visible = true;
    qreal m_opacity = 1.0;
    std::optional<QColor> m_colorOverride;
    QColor m_themeColor;
};
#endif
