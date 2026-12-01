#include "Undo.h"

void UndoStack::push(std::unique_ptr<Command> command, bool allowMerge) {
    command->redo();

    if (index_ < commands_.size()) {
        commands_.resize(index_);
        if (cleanIndex_ > static_cast<long>(index_)) cleanIndex_ = -1;
    }

    const bool canMerge = allowMerge && !mergeBroken_ && index_ > 0 && cleanIndex_ != static_cast<long>(index_);
    if (canMerge && commands_[index_ - 1]->mergeWith(*command)) {
        notify();
        return;
    }

    commands_.push_back(std::move(command));
    ++index_;
    mergeBroken_ = !allowMerge;

    if (commands_.size() > limit_) {
        commands_.erase(commands_.begin());
        --index_;
        if (cleanIndex_ >= 0) --cleanIndex_;
        if (cleanIndex_ < 0) cleanIndex_ = -1;
    }
    notify();
}

void UndoStack::undo() {
    if (!canUndo()) return;
    commands_[index_ - 1]->undo();
    --index_;
    mergeBroken_ = true;
    notify();
}

void UndoStack::redo() {
    if (!canRedo()) return;
    commands_[index_]->redo();
    ++index_;
    mergeBroken_ = true;
    notify();
}

void UndoStack::clear() {
    commands_.clear();
    index_ = 0;
    cleanIndex_ = 0;
    mergeBroken_ = true;
    notify();
}
