#ifdef PS2_PLATFORM

#include "ps2/storage/save/Ps2SaveStorage.h"
#include "ps2/storage/save/Ps2MemoryCard.h"
#include "ps2/storage/Ps2Storage.h"
#include "ps2/storage/assets/Ps2Assets.h"
#include "platform/storage/PathUtils.h"

namespace
{

struct SaveStorageState
{
    Ps2SaveStorage::Target target = Ps2SaveStorage::Target::Disabled;
    std::string displayRoot;
};

SaveStorageState& state()
{
    static SaveStorageState value;
    return value;
}

// From erluza e363820a: saves live inside the install folder, next to data/.
// Following the resolved install directory lets the folder be named anything
// (e.g. MCBETA or OptiCraft152). Only when the install cannot hold them
// (disc or host:) do saves fall back to the conventional name on mass:.
std::string resolveMassSaveRoot()
{
    std::string massRoot = Ps2Storage::massRoot();
    if (massRoot.empty())
        massRoot = "mass:/";

    const bool installIsWritable = Ps2Assets::source() == Ps2Assets::Source::UsbMass ||
                                   Ps2Assets::source() == Ps2Assets::Source::HardDisk;
    const std::string installDir = Ps2Assets::installDir();
    if (installIsWritable && !installDir.empty())
        return installDir;

    return PlatformStorage::join(massRoot, Ps2AssetLocator::INSTALL_FOLDER);
}

} // namespace

namespace Ps2SaveStorage
{

void setTarget(Target targetValue)
{
    state().target = targetValue;
    state().displayRoot.clear();

    if (targetValue == Target::MassStorage)
        state().displayRoot = resolveMassSaveRoot();
}

Target target()
{
    return state().target;
}

bool enabled()
{
    return state().target != Target::Disabled;
}

std::string rootFor(Target targetValue)
{
    switch (targetValue)
    {
        case Target::MemoryCard:
            return Ps2MemoryCard::rootPath();
        case Target::MassStorage:
            if (state().target == Target::MassStorage && !state().displayRoot.empty())
                return state().displayRoot;
            return resolveMassSaveRoot();
        case Target::Disabled:
        default:
            return "nosave:";
    }
}

std::string root()
{
    return rootFor(state().target);
}

const char* displayRoot()
{
    switch (state().target)
    {
        case Target::MemoryCard:
            return Ps2MemoryCard::rootPath();
        case Target::MassStorage:
            return state().displayRoot.c_str();
        case Target::Disabled:
        default:
            return "(disabled)";
    }
}

} // namespace Ps2SaveStorage

#endif // PS2_PLATFORM
