#include "PluginEditor.h"

#include "Parameters.h"

namespace @NAME@
{

PluginEditor::PluginEditor (PluginProcessor& p)
    : EditorShell (p, p.session(), { "@PRODUCT@", parameters::globalBypassId }),
      footerComponent (p, p.parameterState(), p.session(),
                       plugkit::ui::PluginFooter::Config::standardOutput (p.parameterState(), parameters::globalBypassId, {},
                                                                          [&p] { return p.autoGainDb(); }))
{
    bodyComponent.setName ("Body");
    open (bodyComponent, footerComponent);
}

} // namespace @NAME@
