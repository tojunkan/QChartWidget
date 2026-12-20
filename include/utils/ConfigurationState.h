#pragma once

// The coordinator publishes all participants before any external notification.
template<class T>
struct ConfigurationState {
    T current{};
    T pending{};

    void publish(const T& resolved) {
        current = resolved;
        pending = current;
    }
};
