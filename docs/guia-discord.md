# Guia: usar o Sucuzinho no Discord

**Status de teste (importante):** o caminho técnico foi medido de verdade nesta máquina: Sucuzinho -> `CABLE Input` -> `CABLE Output`
entrega a voz processada (com os efeitos, e silêncio quando mudo). Os **passos de menu do Discord abaixo NÃO foram executados por mim**
(nomes de menus mudam entre versões e idiomas). Se algo for diferente na sua versão, vale o princípio: *o microfone do Discord tem que ser o `CABLE Output`*.

## Passo a passo

1. Abra o **Sucuzinho** e confira, no Painel, que aparece "Ligado: seu microfone -> CABLE Input" e que o medidor Entrada mexe.
2. Abra o **Discord** → engrenagem **Configurações de usuário** (ao lado do seu nome) → **Voz e vídeo**.
3. Em **Dispositivo de entrada**, escolha **CABLE Output (VB-Audio Virtual Cable)**.
   (Se você marcou "Usar o Sucuzinho como microfone padrão do Windows" em Configurações > Áudio, o "Padrão" já é o CABLE Output, mas escolher o CABLE Output de propósito é mais seguro.)
4. Em **Dispositivo de saída**, deixe o seu **fone** (não o CABLE Input: senão você não ouve ninguém).
5. Use **Vamos verificar o microfone** (teste do Discord) e fale: a barra do Discord deve mexer, e o que volta deve ter o efeito.
6. Recomendado para efeitos de voz:
   - **Sensibilidade de entrada:** automática ligada, ou ajuste manual se o Discord cortar o começo das frases.
   - **Redução de ruído / Cancelamento de eco / Controle automático de ganho** do Discord: **desligue** (o Sucuzinho já cuida do volume e do ruído). Com a **Supressão de ruído em Krisp** e o **Cancelamento de eco** ligados, o Discord pode cortar a voz alterada ou dizer "não está detectando nenhuma entrada", mesmo com o cabo certo. Ponha a supressão em **Nenhum** e desligue o eco.
7. Teste com um amigo ou numa chamada só sua antes de entrar numa sala.

## Dicas

- O **Painel → Microfone mudo** do Sucuzinho silencia para o Discord (independe do botão mudo do Discord).
- **Volume baixo no Discord?** Na medição deste projeto, o caminho pelo VB-Cable reduz uns **5,7 dB** (um tom direto no CABLE Input sai -5,7 dB no CABLE Output). Confira no Windows: Configurações de som → Mais configurações de som → Reprodução → CABLE Input → Propriedades → Níveis (deixe em 100) e o mesmo em Gravação → CABLE Output. Aumente o ganho do microfone no Discord se precisar.
- Para voltar à sua voz normal rápido: escolha **Voz original** no Painel ou aperte **Ctrl+Shift+F9** (aba **Atalhos**, funciona com o Discord ou o jogo na frente). Não precisa trocar o microfone do Discord: ele fica sempre em "CABLE Output".
- Troque de preset no Painel (favoritos). A troca é suave, sem estalo.

## Se não funcionar

- O Discord não lista o CABLE Output: o VB-Cable não está instalado, ou falta reiniciar o computador.
- O Discord mostra a barra parada: no Sucuzinho veja se "Microfone mudo" está marcado e se o medidor **Saída** mexe.
- Voz atrasada: veja a seção "Voz atrasada" do manual.
