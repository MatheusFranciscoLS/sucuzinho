#include "DefaultMic.h"

#include "AudioEngine.h"

#include <vc_core/DefaultMicPolicy.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propsys.h>
#endif

namespace defaultmic {

Snapshot Snapshot::fromString(const juce::String& s) {
    Snapshot r;
    juce::StringArray p;
    p.addTokens(s, "|", "");
    if (p.size() == 3) {
        r.console = p[0];
        r.multimedia = p[1];
        r.communications = p[2];
    }
    return r;
}

#ifdef _WIN32
namespace {

// Interface não documentada que o próprio Windows usa para trocar o dispositivo padrão (a mesma de vários
// programas de troca de som). A ordem dos métodos precisa ser exatamente esta.
struct DECLSPEC_UUID("f8679f50-850a-41cf-9c72-430f290290c8") IPolicyConfig : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX*, WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, const PROPERTYKEY&, PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};
class DECLSPEC_UUID("870af99c-171d-4f9e-af0d-e63df40c2bc9") CPolicyConfigClient;

template <class T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() {
        if (p != nullptr)
            p->Release();
    }
    T** put() { return &p; }
    T* operator->() const { return p; }
    explicit operator bool() const { return p != nullptr; }
};

void initCom() { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); } // S_FALSE/RPC_E_CHANGED_MODE: já iniciado, serve

constexpr ERole kRoles[3] = {eConsole, eMultimedia, eCommunications};

juce::String idOf(IMMDevice* d) {
    LPWSTR w = nullptr;
    juce::String r;
    if (d != nullptr && SUCCEEDED(d->GetId(&w)) && w != nullptr)
        r = juce::String(w);
    if (w != nullptr)
        CoTaskMemFree(w);
    return r;
}

} // namespace

Snapshot current() {
    initCom();
    Snapshot s;
    Com<IMMDeviceEnumerator> en;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(en.put()))))
        return s;
    juce::String* out[3] = {&s.console, &s.multimedia, &s.communications};
    for (int i = 0; i < 3; ++i) {
        Com<IMMDevice> d;
        if (SUCCEEDED(en->GetDefaultAudioEndpoint(eCapture, kRoles[i], d.put())))
            *out[i] = idOf(d.p);
    }
    return s;
}

juce::String friendlyName(const juce::String& id) {
    initCom();
    Com<IMMDeviceEnumerator> en;
    if (id.isEmpty() || FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(en.put()))))
        return {};
    Com<IMMDevice> d;
    if (FAILED(en->GetDevice(id.toWideCharPointer(), d.put())))
        return {};
    Com<IPropertyStore> ps;
    if (FAILED(d->OpenPropertyStore(STGM_READ, ps.put())))
        return {};
    PROPVARIANT v;
    PropVariantInit(&v);
    juce::String r;
    if (SUCCEEDED(ps->GetValue(PKEY_Device_FriendlyName, &v)) && v.vt == VT_LPWSTR && v.pwszVal != nullptr)
        r = juce::String(v.pwszVal);
    PropVariantClear(&v);
    return r;
}

juce::String findCableOutputId() { return findCaptureId("CABLE Output"); }

juce::String findCaptureId(const juce::String& namePrefix) {
    initCom();
    Com<IMMDeviceEnumerator> en;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(en.put()))))
        return {};
    Com<IMMDeviceCollection> col;
    if (FAILED(en->EnumAudioEndpoints(eCapture, DEVICE_STATE_ACTIVE, col.put())))
        return {};
    UINT n = 0;
    col->GetCount(&n);
    for (UINT i = 0; i < n; ++i) {
        Com<IMMDevice> d;
        if (FAILED(col->Item(i, d.put())))
            continue;
        const auto id = idOf(d.p);
        if (friendlyName(id).startsWithIgnoreCase(namePrefix))
            return id;
    }
    return {};
}

bool setAll(const Snapshot& s) {
    initCom();
    Com<IPolicyConfig> pc;
    if (FAILED(CoCreateInstance(__uuidof(CPolicyConfigClient), nullptr, CLSCTX_ALL, __uuidof(IPolicyConfig), reinterpret_cast<void**>(pc.put()))))
        return false;
    const juce::String* ids[3] = {&s.console, &s.multimedia, &s.communications};
    bool ok = true;
    for (int i = 0; i < 3; ++i)
        if (ids[i]->isNotEmpty())
            ok = SUCCEEDED(pc->SetDefaultEndpoint(ids[i]->toWideCharPointer(), kRoles[i])) && ok;
    return ok;
}

#else
Snapshot current() { return {}; }
juce::String friendlyName(const juce::String&) { return {}; }
juce::String findCaptureId(const juce::String&) { return {}; }
juce::String findCableOutputId() { return {}; }
bool setAll(const Snapshot&) { return false; }
#endif

} // namespace defaultmic

// ---------------------------------------------------------------------------------------------------------------

namespace {
constexpr const char* kEnabledKey = "systemMic";
constexpr const char* kPrevKey = "systemMic.prev"; // padrões de antes da troca; vazio = não trocamos nada
} // namespace

DefaultMic::DefaultMic(AudioEngine& engine) : engine_(engine) {
    applied_ = defaultmic::Snapshot::fromString(engine_.settings().getValue(kPrevKey)).empty() == false;
    startTimer(1000);
}

DefaultMic::~DefaultMic() {
    stopTimer();
    restoreNow();
}

bool DefaultMic::enabled() const { return engine_.settings().getBoolValue(kEnabledKey, false); }

void DefaultMic::setEnabled(bool on) {
    userOverride_ = false;
    engine_.settings().setValue(kEnabledKey, on);
    engine_.settings().saveIfNeeded();
    timerCallback();
}

void DefaultMic::restoreNow() {
    if (applied_)
        restore();
}

juce::String DefaultMic::statusText() const {
    if (!enabled())
        return {};
    if (userOverride_)
        return juce::String::fromUTF8("O microfone padrão foi trocado fora do Sucuzinho. Ele não mexe mais até o áudio parar ou você religar a opção.");
    if (lastError_.isNotEmpty())
        return lastError_;
    if (applied_)
        return juce::String::fromUTF8("Ativo: o microfone padrão do Windows é o CABLE Output enquanto o Sucuzinho está ligado.");
    return juce::String::fromUTF8("Ligado: vale quando o áudio do Sucuzinho estiver passando para o cabo.");
}

void DefaultMic::timerCallback() {
    if (!enabled() && !applied_)
        return; // recurso desligado e nada para devolver: não mexe no Windows
    const auto c = engine_.choice();
    const auto st = engine_.status();
    const auto cableId = defaultmic::findCableOutputId();

    if (userOverride_) {
        if (enabled() && st.running)
            return; // o usuário escolheu outro microfone: respeita enquanto o áudio estiver rodando
        userOverride_ = false;
    }

    vc::DefaultMicState s;
    s.enabled = enabled();
    s.engineRunning = st.running;
    s.routeToCable = c.output.containsIgnoreCase("cable input");
    s.inputIsNotCable = !c.input.containsIgnoreCase("cable");
    s.cableOutputPresent = cableId.isNotEmpty();
    s.applied = applied_;
    s.defaultIsCable = cableId.isNotEmpty() && defaultmic::current().console == cableId;

    switch (vc::decideDefaultMic(s)) {
    case vc::DefaultMicAction::Apply: apply(); break;
    case vc::DefaultMicAction::Restore: restore(); break;
    case vc::DefaultMicAction::Forget:
        forget();
        userOverride_ = true;
        break;
    case vc::DefaultMicAction::None: break;
    }
}

void DefaultMic::apply() {
    const auto prev = defaultmic::current();
    const auto cableId = defaultmic::findCableOutputId();
    if (prev.empty() || cableId.isEmpty())
        return;
    // Guarda ANTES de trocar: se o app cair no meio, a próxima abertura sabe o que devolver.
    engine_.settings().setValue(kPrevKey, prev.toString());
    engine_.settings().saveIfNeeded();
    defaultmic::Snapshot cable{cableId, cableId, cableId};
    if (defaultmic::setAll(cable)) {
        applied_ = true;
        lastError_.clear();
    } else {
        engine_.settings().removeValue(kPrevKey);
        engine_.settings().saveIfNeeded();
        lastError_ = juce::String::fromUTF8("Não consegui trocar o microfone padrão do Windows.");
    }
}

void DefaultMic::restore() {
    const auto prev = defaultmic::Snapshot::fromString(engine_.settings().getValue(kPrevKey));
    if (!prev.empty())
        defaultmic::setAll(prev);
    forget();
}

void DefaultMic::forget() {
    engine_.settings().removeValue(kPrevKey);
    engine_.settings().saveIfNeeded();
    applied_ = false;
}
