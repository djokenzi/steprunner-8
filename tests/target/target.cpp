// A plugin to link to: 40 parameters that hold exactly what they are given.
#include "mpc_plugin.h"
class Target : public mpc::Plugin {
    static mpc::PluginInfo info() { mpc::PluginInfo i; i.name = TARGET_UID == 0x54677431 ? "Alpha Synth" : "Beta Synth"; i.vendor = "test"; i.uniqueId = TARGET_UID; i.isInstrument = true; i.numInputs = 0; return i; }
public:
    Target() : Plugin(info()) { for (int i = 0; i < 40; ++i) { std::string n = i == 0 ? "Filter Cutoff" : i == 1 ? "Resonance" : i == 36 || i == 38 ? "Send" : "Param " + std::to_string(i); addParam(mpc::floatParam(("p" + std::to_string(i)).c_str(), n.c_str(), 0, 1, 1.f / 3)); } }
    void process(mpc::ProcessContext&) override {}
};
MPC_PLUGIN_ENTRY(Target)
