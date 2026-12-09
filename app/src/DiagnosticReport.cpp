#include "DiagnosticReport.h"

#include "AppState.h"
#include "DefaultMic.h"

#include <juce_events/juce_events.h>

namespace {
juce::String yesNo(bool b) { return b ? juce::String::fromUTF8("sim") : juce::String("nao"); }
juce::String ms(int samples, double sr) { return sr > 0 ? juce::String(samples * 1000.0 / sr, 1) + " ms" : juce::String("-"); }
} // namespace

juce::String buildDiagnosticReport(AppState& s) {
    auto& eng = s.engine();
    const auto st = eng.status();
    const auto ch = eng.choice();
    const auto d = eng.diagnostics();
    const auto cur = defaultmic::current();
    juce::String r;
    const auto line = [&r](const juce::String& t) { r << t << "\n"; };
    line("Relatorio do Sucuzinho");
    line("Versao: " + juce::String(JUCE_APPLICATION_VERSION_STRING) + (juce::JUCEApplicationBase::getCommandLineParameters().contains("--instancia-teste") ? " (instancia de teste)" : ""));
    line("Gerado em: " + juce::Time::getCurrentTime().toString(true, true));
    line("Windows: " + juce::SystemStats::getOperatingSystemName());
    line("");
    line("[Audio]");
    line("Estado: " + juce::String(st.running ? "ligado" : "parado") + (st.message.isNotEmpty() ? " - " + st.message : juce::String()));
    line("Aviso: " + (st.warning.isNotEmpty() ? st.warning : juce::String("nenhum")));
    line("Modo: " + ch.mode);
    line("Microfone: " + ch.input);
    line("Saida: " + ch.output);
    line("VB-Cable instalado: " + yesNo(eng.cableInstalled()));
    line("Taxa: " + juce::String(st.sampleRate, 0) + " Hz, buffer " + juce::String(st.bufferSize) + " amostras");
    line("Latencia: entrada " + ms(st.inputLatency, st.sampleRate) + ", saida " + ms(st.outputLatency, st.sampleRate) + ", efeitos " +
         ms(st.effectsLatency, st.sampleRate));
    line("Canais: " + juce::String(st.numInputChannels) + " -> " + juce::String(st.numOutputChannels));
    line("Falhas de buffer (driver): " + (st.xruns >= 0 ? juce::String(st.xruns) : juce::String("nao informado")));
    line("Estouros: entrada " + juce::String(eng.inputClips().events()) + ", saida " + juce::String(eng.outputClips().events()));
    line("");
    line("[Contadores desta sessao]");
    line("Reaberturas automaticas: " + juce::String(d.reopens));
    line("Audio parado detectado: " + juce::String(d.stalls));
    line("Dispositivo sumiu da lista: " + juce::String(d.missingDevice));
    line("Avisos de silencio total: " + juce::String(d.silenceAlerts));
    line("");
    line("[Microfone padrao do Windows]");
    line("Opcao do Sucuzinho ligada: " + yesNo(s.systemMic().enabled()));
    line("Aplicada agora: " + yesNo(s.systemMic().applied()));
    line("Console: " + defaultmic::friendlyName(cur.console));
    line("Multimidia: " + defaultmic::friendlyName(cur.multimedia));
    line("Comunicacao: " + defaultmic::friendlyName(cur.communications));
    line("");
    line("[Ultimos eventos]");
    if (d.recentEvents.isEmpty())
        line("(nenhum)");
    for (const auto& e : d.recentEvents)
        line(e);
    return r.replace("\n", "\r\n");
}
