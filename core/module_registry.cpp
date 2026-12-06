#include "core/module.h"
#include "core/config.h"
#include "core/log.h"

namespace eqol {

ModuleRegistry& ModuleRegistry::Instance() {
    static ModuleRegistry reg;
    return reg;
}

void ModuleRegistry::Register(std::unique_ptr<IModule> mod) {
    if (mod) {
        modules_.push_back(std::move(mod));
    }
}

void ModuleRegistry::InitAllEnabled() {
    for (auto& mod : modules_) {
        bool enabled = config::GetBool("modules", mod->Id(), true);
        if (!enabled) {
            log::Info("Module '%s' disabled in config", mod->Id());
            continue;
        }
        log::Info("Initializing module '%s' (%s)...", mod->Id(), mod->DisplayName());
        if (mod->Init()) {
            active_.push_back(mod.get());
            log::Info("Module '%s' ACTIVE", mod->Id());
        } else {
            log::Warn("Module '%s' failed to initialize and was left inactive", mod->Id());
        }
    }
}

void ModuleRegistry::ShutdownAll() {
    for (auto it = active_.rbegin(); it != active_.rend(); ++it) {
        log::Info("Shutting down module '%s'...", (*it)->Id());
        (*it)->Shutdown();
    }
    active_.clear();
}

} // namespace eqol
