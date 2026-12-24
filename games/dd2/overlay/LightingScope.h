#pragma once

namespace stereolighting {

// Preserve the user's render setting for non-stereo modes. Renderer changes
// while forced are remembered so the latest ordinary setting can be restored.
struct Option {
    int target;
    int minimum;
    int maximum;
    int original = 0;
    bool overridden = false;

    bool Valid(int value) const { return value >= minimum && value <= maximum; }

    int Enter(int current) {
        if (!Valid(current)) return current;
        if (!overridden || current != target) original = current;
        overridden = true;
        return target;
    }

    int Leave(int current) {
        const int next = overridden && current == target ? original : current;
        overridden = false;
        return next;
    }

    void NewRenderer() { overridden = false; }
};

} // namespace stereolighting
