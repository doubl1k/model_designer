#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

class Command {
public:
    virtual ~Command() = default;
    virtual void redo() = 0;
    virtual void undo() = 0;
    virtual std::string text() const = 0;
    virtual bool mergeWith(const Command&) { return false; }
};

class UndoStack {
public:
    using Listener = std::function<void()>;

    void push(std::unique_ptr<Command> command, bool allowMerge = false);

    bool canUndo() const { return index_ > 0; }
    bool canRedo() const { return index_ < commands_.size(); }
    void undo();
    void redo();
    std::string undoText() const { return canUndo() ? commands_[index_ - 1]->text() : std::string(); }
    std::string redoText() const { return canRedo() ? commands_[index_]->text() : std::string(); }

    void breakMerge() { mergeBroken_ = true; }

    void setClean() { cleanIndex_ = static_cast<long>(index_); mergeBroken_ = true; notify(); }
    bool isClean() const { return cleanIndex_ == static_cast<long>(index_); }

    void clear();

    void setLimit(std::size_t limit) { limit_ = limit; }

    void setListener(Listener listener) { listener_ = std::move(listener); }

private:
    void notify() {
        if (listener_) listener_();
    }

    std::vector<std::unique_ptr<Command>> commands_;
    std::size_t index_ = 0;
    long cleanIndex_ = 0;
    bool mergeBroken_ = true;
    std::size_t limit_ = 500;
    Listener listener_;
};
