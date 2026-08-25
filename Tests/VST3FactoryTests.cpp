#include <pluginterfaces/base/ipluginbase.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivstcomponent.h>
#include <pluginterfaces/vst/ivsteditcontroller.h>
#include <pluginterfaces/vst/ivstmessage.h>

#include <filesystem>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
 #include <windows.h>
#elif defined(__APPLE__)
 #include <CoreFoundation/CoreFoundation.h>
#elif defined(__linux__) || defined(__FreeBSD__)
 #include <dlfcn.h>
#endif

namespace
{
using GetPluginFactoryFn = Steinberg::IPluginFactory* (PLUGIN_API*)();

class Vst3Module final
{
public:
    bool open (const std::string& modulePath)
    {
       #if defined(_WIN32)
        handle = LoadLibraryW (std::filesystem::path (modulePath).wstring().c_str());

        if (handle == nullptr)
            return false;

        entry = reinterpret_cast<ModuleEntryFn> (GetProcAddress (handle, "InitDll"));
        exit = reinterpret_cast<ModuleExitFn> (GetProcAddress (handle, "ExitDll"));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            GetProcAddress (handle, "GetPluginFactory"));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr || ! entry())
        {
            close();
            return false;
        }
       #elif defined(__APPLE__)
        const auto bundleDirectory = std::filesystem::path (modulePath)
                                         .parent_path().parent_path().parent_path();
        const auto bundlePath = bundleDirectory.string();
        auto* url = CFURLCreateFromFileSystemRepresentation (
            kCFAllocatorDefault,
            reinterpret_cast<const UInt8*> (bundlePath.c_str()),
            static_cast<CFIndex> (bundlePath.size()),
            true);

        if (url != nullptr)
        {
            handle = CFBundleCreate (kCFAllocatorDefault, url);
            CFRelease (url);
        }

        if (handle == nullptr || ! CFBundleLoadExecutable (handle))
        {
            close();
            return false;
        }

        entry = reinterpret_cast<ModuleEntryFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("bundleEntry")));
        exit = reinterpret_cast<ModuleExitFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("bundleExit")));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            CFBundleGetFunctionPointerForName (handle, CFSTR ("GetPluginFactory")));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr
            || ! entry (handle))
        {
            close();
            return false;
        }
       #elif defined(__linux__) || defined(__FreeBSD__)
        handle = dlopen (modulePath.c_str(), RTLD_NOW | RTLD_LOCAL);

        if (handle == nullptr)
            return false;

        entry = reinterpret_cast<ModuleEntryFn> (dlsym (handle, "ModuleEntry"));
        exit = reinterpret_cast<ModuleExitFn> (dlsym (handle, "ModuleExit"));
        getFactory = reinterpret_cast<GetPluginFactoryFn> (
            dlsym (handle, "GetPluginFactory"));

        if (entry == nullptr || exit == nullptr || getFactory == nullptr
            || ! entry (handle))
        {
            close();
            return false;
        }
       #else
        (void) modulePath;
        return false;
       #endif

        initialised = true;
        return true;
    }

    Steinberg::IPluginFactory* createFactory() const
    {
        return getFactory != nullptr ? getFactory() : nullptr;
    }

    bool close()
    {
        auto ok = true;

        if (initialised && exit != nullptr)
            ok = exit();

        initialised = false;
        entry = nullptr;
        exit = nullptr;
        getFactory = nullptr;

       #if defined(_WIN32)
        if (handle != nullptr)
            FreeLibrary (std::exchange (handle, nullptr));
       #elif defined(__APPLE__)
        if (handle != nullptr)
        {
            CFBundleUnloadExecutable (handle);
            CFRelease (handle);
            handle = nullptr;
        }
       #elif defined(__linux__) || defined(__FreeBSD__)
        if (handle != nullptr)
        {
            dlclose (handle);
            handle = nullptr;
        }
       #endif

        return ok;
    }

    ~Vst3Module()
    {
        close();
    }

private:
   #if defined(_WIN32)
    using ModuleEntryFn = bool (*)();
    using ModuleExitFn = bool (*)();
    HMODULE handle = nullptr;
   #elif defined(__APPLE__)
    using ModuleEntryFn = bool (*) (CFBundleRef);
    using ModuleExitFn = bool (*)();
    CFBundleRef handle = nullptr;
   #elif defined(__linux__) || defined(__FreeBSD__)
    using ModuleEntryFn = bool (*) (void*);
    using ModuleExitFn = bool (*)();
    void* handle = nullptr;
   #endif

    ModuleEntryFn entry = nullptr;
    ModuleExitFn exit = nullptr;
    GetPluginFactoryFn getFactory = nullptr;
    bool initialised = false;
};

std::string toAscii (const Steinberg::Vst::TChar* text)
{
    std::string result;

    while (*text != 0)
        result.push_back (static_cast<char> (*text++));

    return result;
}

bool checkController (Steinberg::IPluginFactory& factory,
                      Steinberg::Vst::IComponent& component)
{
    Steinberg::TUID controllerCid {};
    void* controllerObject = nullptr;

    if (component.getControllerClassId (controllerCid) != Steinberg::kResultOk
        || factory.createInstance (controllerCid,
                                   Steinberg::Vst::IEditController::iid,
                                   &controllerObject) != Steinberg::kResultOk
        || controllerObject == nullptr)
    {
        std::cerr << "Could not create the VST3 edit controller\n";
        return false;
    }

    auto* controller = static_cast<Steinberg::Vst::IEditController*> (
        controllerObject);
    auto ok = controller->initialize (nullptr) == Steinberg::kResultOk;
    auto foundCensor = false;
    auto foundLevel = false;
    Steinberg::Vst::IConnectionPoint* componentConnection = nullptr;
    Steinberg::Vst::IConnectionPoint* controllerConnection = nullptr;

    if (ok)
    {
        void* componentConnectionObject = nullptr;
        void* controllerConnectionObject = nullptr;
        const auto haveConnections = component.queryInterface (
                Steinberg::Vst::IConnectionPoint::iid,
                &componentConnectionObject) == Steinberg::kResultOk
            && componentConnectionObject != nullptr
            && controller->queryInterface (
                Steinberg::Vst::IConnectionPoint::iid,
                &controllerConnectionObject) == Steinberg::kResultOk
            && controllerConnectionObject != nullptr;
        componentConnection = static_cast<Steinberg::Vst::IConnectionPoint*> (
            componentConnectionObject);
        controllerConnection = static_cast<Steinberg::Vst::IConnectionPoint*> (
            controllerConnectionObject);

        ok = haveConnections
          && componentConnection->connect (controllerConnection) == Steinberg::kResultOk
          && controllerConnection->connect (componentConnection) == Steinberg::kResultOk;

        if (! ok)
            std::cerr << "Could not connect the VST3 component and controller\n";

        for (Steinberg::int32 index = 0;
             index < controller->getParameterCount();
             ++index)
        {
            Steinberg::Vst::ParameterInfo info {};

            if (controller->getParameterInfo (index, info) != Steinberg::kResultOk)
                continue;

            const auto title = toAscii (info.title);
            foundCensor = foundCensor || title == "Censor";
            foundLevel = foundLevel || title == "Level";
        }

        if (componentConnection != nullptr && controllerConnection != nullptr)
        {
            controllerConnection->disconnect (componentConnection);
            componentConnection->disconnect (controllerConnection);
        }

        if (controllerConnection != nullptr)
            controllerConnection->release();

        if (componentConnection != nullptr)
            componentConnection->release();

        controller->terminate();
    }

    if (! ok)
        std::cerr << "Could not initialize the VST3 edit controller\n";
    else if (! foundCensor || ! foundLevel)
        std::cerr << "Expected Censor and Level parameters were not exposed\n";

    controller->release();
    return ok && foundCensor && foundLevel;
}

bool checkMonoBusNegotiation (Steinberg::Vst::IComponent& component,
                              Steinberg::Vst::IAudioProcessor& processor)
{
    using namespace Steinberg::Vst;

    SpeakerArrangement monoInput = SpeakerArr::kMono;
    SpeakerArrangement monoOutput = SpeakerArr::kMono;
    const auto acceptedMono = processor.setBusArrangements (
        &monoInput, 1, &monoOutput, 1) == Steinberg::kResultOk;

    SpeakerArrangement actualInput = SpeakerArr::kEmpty;
    SpeakerArrangement actualOutput = SpeakerArr::kEmpty;
    BusInfo inputInfo {};
    BusInfo outputInfo {};
    const auto exposedMono = processor.getBusArrangement (kInput, 0,
                                                          actualInput)
                                  == Steinberg::kResultOk
                          && processor.getBusArrangement (kOutput, 0,
                                                          actualOutput)
                                  == Steinberg::kResultOk
                          && actualInput == SpeakerArr::kMono
                          && actualOutput == SpeakerArr::kMono
                          && component.getBusInfo (kAudio, kInput, 0, inputInfo)
                                  == Steinberg::kResultOk
                          && component.getBusInfo (kAudio, kOutput, 0, outputInfo)
                                  == Steinberg::kResultOk
                          && inputInfo.channelCount == 1
                          && outputInfo.channelCount == 1;

    SpeakerArrangement mismatchedInput = SpeakerArr::kMono;
    SpeakerArrangement mismatchedOutput = SpeakerArr::kStereo;
    const auto rejectedMismatch = processor.setBusArrangements (
        &mismatchedInput, 1, &mismatchedOutput, 1) != Steinberg::kResultOk;

    SpeakerArrangement stereoInput = SpeakerArr::kStereo;
    SpeakerArrangement stereoOutput = SpeakerArr::kStereo;
    const auto restoredStereo = processor.setBusArrangements (
        &stereoInput, 1, &stereoOutput, 1) == Steinberg::kResultOk;

    if (! acceptedMono || ! exposedMono)
        std::cerr << "VST3 component did not negotiate one mono input/output bus\n";

    if (! rejectedMismatch)
        std::cerr << "VST3 component accepted mismatched mono/stereo buses\n";

    if (! restoredStereo)
        std::cerr << "VST3 component could not restore its stereo layout\n";

    return acceptedMono && exposedMono && rejectedMismatch && restoredStereo;
}

bool checkComponent (Steinberg::IPluginFactory& factory,
                     const Steinberg::PClassInfo2& classInfo)
{
    void* object = nullptr;

    if (factory.createInstance (classInfo.cid,
                                Steinberg::Vst::IComponent::iid,
                                &object) != Steinberg::kResultOk
        || object == nullptr)
    {
        std::cerr << "Could not create the VST3 audio component\n";
        return false;
    }

    auto* component = static_cast<Steinberg::Vst::IComponent*> (object);

    if (component->initialize (nullptr) != Steinberg::kResultOk)
    {
        std::cerr << "Could not initialize the VST3 audio component\n";
        component->release();
        return false;
    }

    Steinberg::Vst::BusInfo inputInfo {};
    Steinberg::Vst::BusInfo outputInfo {};
    const auto busContractOk = component->getBusCount (Steinberg::Vst::kAudio,
                                      Steinberg::Vst::kInput) == 1
           && component->getBusCount (Steinberg::Vst::kAudio,
                                      Steinberg::Vst::kOutput) == 1
           && component->getBusInfo (Steinberg::Vst::kAudio,
                                     Steinberg::Vst::kInput,
                                     0,
                                     inputInfo) == Steinberg::kResultOk
           && component->getBusInfo (Steinberg::Vst::kAudio,
                                     Steinberg::Vst::kOutput,
                                     0,
                                     outputInfo) == Steinberg::kResultOk
           && inputInfo.channelCount == 2
           && outputInfo.channelCount == 2;
    const auto controllerOk = checkController (factory, *component);
    auto ok = busContractOk && controllerOk;

    if (! busContractOk)
        std::cerr << "Expected one stereo input and one stereo output bus\n";

    void* processorObject = nullptr;
    const auto gotProcessor = component->queryInterface (
        Steinberg::Vst::IAudioProcessor::iid,
        &processorObject) == Steinberg::kResultOk
                           && processorObject != nullptr;
    auto* processor = static_cast<Steinberg::Vst::IAudioProcessor*> (
        processorObject);
    ok = ok && gotProcessor;

    if (! gotProcessor)
        std::cerr << "Component did not expose IAudioProcessor\n";

    if (processor != nullptr)
    {
        ok = checkMonoBusNegotiation (*component, *processor) && ok;

        Steinberg::Vst::ProcessSetup setup {};
        setup.processMode = Steinberg::Vst::kRealtime;
        setup.symbolicSampleSize = Steinberg::Vst::kSample32;
        setup.maxSamplesPerBlock = 512;
        setup.sampleRate = 48000.0;

        if (processor->setupProcessing (setup) != Steinberg::kResultOk
            || component->setActive (true) != Steinberg::kResultOk)
        {
            std::cerr << "Component could not enter active 48 kHz processing\n";
            ok = false;
        }
        else
        {
            const auto processingContractOk = processor->getLatencySamples() == 0
                                           && processor->getTailSamples()
                                                  == Steinberg::Vst::kNoTail;

            if (! processingContractOk)
                std::cerr << "Unexpected VST3 latency or tail reporting\n";

            ok = processingContractOk && ok;
            component->setActive (false);
        }

        processor->release();
    }

    component->terminate();
    component->release();
    return ok;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected the VST3 module binary path\n";
        return 1;
    }

    Vst3Module module;

    if (! module.open (argv[1]))
    {
        std::cerr << "Could not load the CensorBeep VST3 module\n";
        return 1;
    }

    auto* factory = module.createFactory();
    void* factory2Object = nullptr;
    auto ok = factory != nullptr
           && factory->queryInterface (Steinberg::IPluginFactory2::iid,
                                       &factory2Object) == Steinberg::kResultOk
           && factory2Object != nullptr;
    auto* factory2 = static_cast<Steinberg::IPluginFactory2*> (factory2Object);
    std::vector<Steinberg::PClassInfo2> audioClasses;

    if (factory2 != nullptr)
    {
        for (Steinberg::int32 index = 0; index < factory2->countClasses(); ++index)
        {
            Steinberg::PClassInfo2 info {};

            if (factory2->getClassInfo2 (index, &info) == Steinberg::kResultOk
                && std::string (info.category) == kVstAudioEffectClass)
                audioClasses.push_back (info);
        }
    }

    if (audioClasses.size() != 1)
        std::cerr << "Expected exactly one VST3 audio class\n";
    else if (std::string (audioClasses.front().name) != "CensorBeep"
             || std::string (audioClasses.front().vendor) != "RusAD")
        std::cerr << "Unexpected VST3 audio class metadata\n";

    ok = ok
      && audioClasses.size() == 1
      && std::string (audioClasses.front().name) == "CensorBeep"
      && std::string (audioClasses.front().vendor) == "RusAD"
      && checkComponent (*factory2, audioClasses.front());

    if (factory2 != nullptr)
        factory2->release();

    if (factory != nullptr)
        factory->release();

    ok = module.close() && ok;

    if (ok)
        std::cout << "CensorBeep VST3 factory contract passed\n";
    else
        std::cerr << "CensorBeep VST3 factory contract failed\n";

    return ok ? 0 : 1;
}
