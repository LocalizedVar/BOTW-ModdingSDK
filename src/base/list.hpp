#pragma once
// The functions that want to be called for something. Filled in ModMain(), on one thread; read from any thread afterwards.
#include "log.hpp"

namespace base {

template <class Function, unsigned kMost = 8> class List {
public:
    // The same one a second time counts once. Null is none.
    void Add(Function f) {
        if (!f) return;
        for (const Function had : *this) if (had == f) return;
        if (m_Count < kMost) m_All[m_Count++] = f;
        else Log("no room for another function: %u are the most", kMost);
    }
    void Clear() { m_Count = 0; }
    const Function* begin() const { return m_All; }
    const Function* end() const { return m_All + m_Count; }

private:
    Function m_All[kMost] = {};
    unsigned m_Count = 0;
};

// Asks all of them: yes only if every one says yes.
template <class... A, unsigned kMost> bool AllSay(const List<bool (*)(A...), kMost>& list, A... what) {
    bool yes = true;
    for (const auto f : list) yes = f(what...) && yes;
    return yes;
}

}  // namespace base
