// The engine bridge's Create Droplet calls.

#include "actions_engine_bridge.h"

#include "api/engine_bridge.h"

namespace pictura {

QString ActionsEngineBridge::validateDroplet(const QString& optionsJson) const
{
    return engine_ ? engine_->droplet_validate(optionsJson) : QString();
}

QString ActionsEngineBridge::dropletText(const QString& name, const QString& optionsJson) const
{
    return engine_ ? engine_->droplet_text(name, optionsJson) : QString();
}

QString ActionsEngineBridge::loadDroplet(const QString& text)
{
    return engine_ ? engine_->droplet_load(text) : QString();
}

} // namespace pictura
