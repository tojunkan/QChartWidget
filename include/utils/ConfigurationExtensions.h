#pragma once
#include <QVector>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <utility>

class QChartAbstractLayer;
class QChartAbstractWidget;

class ConfigurationExtensions {
public:
    template<class T> const T* get() const {
        auto it = blocks.find(typeid(T));
        return it == blocks.end() ? nullptr : static_cast<const T*>(it->second.get());
    }
private:
    friend class QChartAbstractWidget;
    friend class QChartAbstractLayer;
    std::unordered_map<std::type_index, std::shared_ptr<const void>> blocks;

    template<class T, class Edit>
    void update(Edit edit, QVector<std::type_index>& changes) {
        const auto* previous = get<T>();
        T value = previous ? *previous : T{};
        edit(value);
        blocks[typeid(T)] = std::make_shared<const T>(std::move(value));
        if (!changes.contains(typeid(T))) changes.append(typeid(T));
    }
};
