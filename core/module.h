#pragma once

#include <memory>
#include <vector>

namespace eqol {

class IModule {
public:
    virtual ~IModule() = default;
    // Config key under [modules] in EnshroudedQoL.ini (e.g. "slot_lock").
    virtual const char* Id() const = 0;
    virtual const char* DisplayName() const = 0;

    // Called during startup if enabled in config. Return false to abort module cleanly.
    virtual bool Init() = 0;
    virtual void Shutdown() = 0;
};

class ModuleRegistry {
public:
    static ModuleRegistry& Instance();

    void Register(std::unique_ptr<IModule> mod);
    void InitAllEnabled();
    void ShutdownAll();

private:
    std::vector<std::unique_ptr<IModule>> modules_;
    std::vector<IModule*> active_;
};

} // namespace eqol
