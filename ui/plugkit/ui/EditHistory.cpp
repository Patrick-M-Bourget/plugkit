// Copied from eq1's plugin/EditHistory.cpp (eq1 at dbb1127), in namespace plugkit::ui; it sets values through
// plugkit::ui::setTogether (SetTogether.h).

#include "EditHistory.h"

#include "SetTogether.h"

namespace plugkit::ui
{

EditHistory::EditHistory (juce::AudioProcessor& p) : processor (p)
{
    processor.addListener (this);
}

EditHistory::~EditHistory()
{
    processor.removeListener (this);
}

std::vector<float> EditHistory::values() const
{
    std::vector<float> result;
    for (auto* parameter : processor.getParameters())
        result.push_back (parameter->getValue());
    return result;
}

void EditHistory::catchUp()
{
    const int restored = restores.load (std::memory_order_acquire);
    if (restoresSeen == restored)
        return;
    restoresSeen = restored;
    undoStack.clear();
    redoStack.clear();
    openGestures = openTransactions = 0;
    gestured.clear();
}

void EditHistory::openStep()
{
    if (openGestures + openTransactions != 1)
        return;
    valuesBefore = values();
    outsideBefore = outside != nullptr ? outside->capture() : juce::ValueTree();
    gestured.clear();
}

void EditHistory::closeStep()
{
    if (editInProgress())
        return;
    const auto valuesAfter = values();
    Step step;
    for (int index : gestured)
    {
        const auto i = static_cast<size_t> (index);
        if (i < valuesAfter.size() && i < valuesBefore.size() && ! juce::exactlyEqual (valuesBefore[i], valuesAfter[i]))
            step.changes.push_back ({ index, valuesBefore[i], valuesAfter[i] });
    }
    gestured.clear();
    if (outside != nullptr)
    {
        if (auto outsideAfter = outside->capture(); ! outsideAfter.isEquivalentTo (outsideBefore))
        {
            step.outsideBefore = outsideBefore;
            step.outsideAfter = outsideAfter;
        }
    }
    outsideBefore = {};
    if (step.changes.empty() && ! step.outsideAfter.isValid())
        return;
    remember (std::move (step));
}

void EditHistory::remember (Step step)
{
    undoStack.push_back (std::move (step));
    if (undoStack.size() > maxSteps)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void EditHistory::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int index)
{
    if (applying)
        return;
    catchUp();
    ++openGestures;
    openStep();
    gestured.insert (index);
}

void EditHistory::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int)
{
    if (applying) return;
    catchUp();
    // An end without its begin (one begun before the history was listening, or before a session was
    // restored) changes nothing.
    if (openGestures == 0)
        return;
    --openGestures;
    closeStep();
}

void EditHistory::beginTransaction()
{
    if (applying) return;
    catchUp();
    ++openTransactions;
    openStep();
}

void EditHistory::endTransaction()
{
    if (applying) return;
    catchUp();
    if (openTransactions == 0)
        return;
    --openTransactions;
    closeStep();
}

void EditHistory::setAsOneEdit (const std::vector<NewValue>& values)
{
    if (applying) return;
    beginTransaction();
    setTogether (values);
    endTransaction();
}

bool EditHistory::performGuarded (Action action)
{
    if (applying || ! action) return false;
    catchUp();
    if (editInProgress()) return false;
    Step step;
    step.action = std::move (action);
    if (! apply (step, Direction::initial)) return false;
    remember (std::move (step));
    return true;
}

bool EditHistory::apply (const Step& step, Direction direction)
{
    const juce::ScopedValueSetter<bool> notAnEdit (applying, true);
    if (step.action)
        return step.action (direction) && upToDate();
    const bool forward = direction == Direction::redo;
    const auto& parameters = processor.getParameters();
    std::vector<NewValue> values;
    for (const auto& change : step.changes)
        values.push_back ({ parameters[change.index], forward ? change.after : change.before });
    setTogether (values);
    if (outside != nullptr && step.outsideAfter.isValid())
        outside->restore (forward ? step.outsideAfter : step.outsideBefore);
    return upToDate();
}

void EditHistory::transfer (std::vector<Step>& from, std::vector<Step>& to, Direction direction)
{
    if (applying) return;
    catchUp();
    if (editInProgress() || from.empty()) return;
    // No stack reference survives a synchronous host callback.
    auto step = std::move (from.back());
    from.pop_back();
    if (apply (step, direction))
        to.push_back (std::move (step));
}

void EditHistory::undo() { transfer (undoStack, redoStack, Direction::undo); }
void EditHistory::redo() { transfer (redoStack, undoStack, Direction::redo); }

} // namespace plugkit::ui
