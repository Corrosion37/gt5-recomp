# GT5 Recomp (português do Brasil)

Esta página traduz o começo do [README em inglês](../README.md). As páginas em inglês são a referência e estão
mais atualizadas; os links abaixo levam a elas. O launcher e o menu F1 do jogo estão em português; o instalador
está em inglês.

Uma adaptação não oficial de **Gran Turismo 5** (PS3) para PC, compilada no seu PC a partir da sua própria cópia
do jogo. Roda no Windows 10 e 11, e existe uma versão nativa para [Linux](LINUX.md). Não confunda com o
[Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), outra adaptação do GT5, nem com as
adaptações do GT5 Prologue.

<a id="master-mod"></a>

## O GT5 Master Mod funciona

O [GT5 Master Mod](https://gt5mm.gt-mod.site/) (de Nenkai e ddm) é compatível com as cópias europeia e norte-americana. No launcher:
**Mods** > **Explorar** > **GT5 Master Mod** > **Instalar**. Esse botão leva o jogo à atualização 2.11, baixa o Master Mod
mais novo do próprio site dele e compila o jogo de novo. [Mais (em inglês)](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## O que é, e o que não é

**É uma recompilação estática.** O código do jogo é traduzido uma vez, no seu PC, para um programa do Windows:

- O código do processador principal do PS3 (PowerPC) é traduzido para C++, e o dos processadores auxiliares (as
  SPUs) para C, pelas ferramentas do [ps3recomp](https://github.com/sp00nznet/ps3recomp). Depois o Clang compila
  tudo para o seu processador x64.
- Tudo em volta do jogo foi escrito de novo para PC: as bibliotecas de sistema do PS3, o chip gráfico (com
  Direct3D 12 ou Vulkan), o som, os controles, os arquivos e os saves. O firmware do PS3 não é necessário.
- Nenhum emulador roda o jogo. O `gt5.exe` é o jogo, compilado. Uma parte pequena continua sendo um
  interpretador: o código dos processadores auxiliares que a tradução não encontrou antes é executado passo a
  passo. O log do jogo conta cada um desses passos; nas partidas verificadas aqui a contagem ficou em zero.

**Onde o RPCS3 entra** (o emulador de PS3), só nestes pontos:

- Na instalação, a ferramenta própria do port lê as chaves de descriptografia da Sony de dois arquivos públicos
  do código do RPCS3 no GitHub, numa versão fixa conferida pelo SHA-256. Este repositório não guarda chaves.
- Os patches da comunidade do RPCS3 (`patch.yml`) podem virar mods na página **Mods** do launcher, se você pedir.
- O RPCS3 foi lido para entender como o PS3 se comporta, mas o código dele não é copiado.
- Saves do RPCS3 podem ser copiados ([saves](FAQ.md#saves)).

**O que não é.**

- Não é o jogo. Você precisa de um dump do seu próprio disco; o jogo é compilado a partir dele no seu PC, e o que
  é compilado nunca deve ser compartilhado. Um download que já vem com o jogo (no Telegram, Bilibili, Baidu,
  Yandex ou em qualquer lugar) não é deste projeto.
- Não está completo. Quase todo o jogo funciona, mas em muitos PCs o processador deixa as corridas abaixo de 60
  quadros por segundo.
- Não é feito pela Sony nem pela Polyphony Digital, nem com elas.

<a id="what-you-need"></a>

## O que você precisa

- **Windows 10 ou 11 de 64 bits**, ou um Linux de 64 bits.
- **Um dump do seu próprio disco de GT5**: Europa (BCES00569), América do Norte (BCUS98114) ou Ásia (BCAS20108),
  como pasta com `PS3_GAME` dentro ou como `.iso` descriptografado. A versão 1.00 do disco basta: as
  atualizações até a 2.17 e o GT5 Master Mod são adicionados depois pelo launcher
  ([o que roda em cada cópia](COMPATIBILITY.md#game-copies)).
- **Um processador de 64 bits com SSE4.2** (Intel desde 2008, AMD desde 2011).
- **Uma placa de vídeo com Direct3D 12** (ou Vulkan).
- **8 GB de memória no mínimo**; com 16 GB a primeira compilação é mais rápida.
- **Uns 25 GB livres** no disco onde você instala.
- **Internet** para a instalação: cerca de 1,5 GB de ferramentas de compilação e o código do port.

<a id="how-long"></a>

## Quanto tempo leva

Cerca de uma hora na primeira vez num PC de mesa recente; mais num notebook ou num processador antigo de 4
núcleos. O instalador calcula uma estimativa para o seu PC e mostra em cada etapa. As atualizações só recompilam o
que mudou: muitas vezes alguns minutos.

<a id="install"></a>

## Instalar em três passos

1. Baixe o **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   na [página de versões](https://github.com/MormonFTP-hub/gt5-recomp/releases) e dê dois cliques nele. Se o
   Windows avisar sobre um arquivo baixado, escolha **Mais informações** e depois **Executar assim mesmo**.
2. Escolha o seu jogo (a pasta do dump com `PS3_GAME` dentro, ou um `.iso`) e uma pasta de instalação, leia a
   linha de licenças acima de **Install** e clique em **Install**.
3. No fim, dê dois cliques em **Gran Turismo 5 (PC)** na área de trabalho e clique em **Jogar**.

Este repositório e o [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) são os únicos lugares oficiais.

<a id="will-it-run"></a>

## Vai rodar no meu PC?

Quase qualquer PC com Windows dos últimos dez anos e uma placa de vídeo com DirectX 12 consegue compilar e
abrir o jogo. As corridas são outra história: na corrida quem manda é o **processador**, não a placa de vídeo, e
um grid completo de 16 carros é o caso mais pesado. O que os jogadores contaram:

- Num processador antigo de 6 núcleos, uma corrida com 16 carros roda a **uns 30 a 35** quadros por segundo com as
  configurações do jogo, e a uns 55 com configurações mais leves. Com 8 adversários ou menos fica em 60 quase sempre.
- Num processador recente de 8 núcleos, ou num de 6 rápido, as corridas rodam a 45-60 e caem na largada.
- Num processador de 4 núcleos ou num notebook, hoje espere bem menos de 30 em corrida.
- O **Steam Deck** roda a quase 60 com as configurações próprias dele; com as do jogo, a uns 33.

O [`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) olha o seu PC antes
de instalar e diz em palavras simples (em inglês) o que esperar: clique com o botão direito > **Executar com o
PowerShell**. Ele não instala nem muda nada e não usa a internet. Mais detalhes e a tabela completa:
[Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## É seguro?

O instalador é um arquivo de texto que você pode ler antes de executar. Ele baixa o código deste projeto e
ferramentas de compilação de código aberto dos lugares [desta lista](SAFETY.md#downloads), confere cada download
com um checksum escrito nos scripts e compila o jogo a partir do seu disco. Tudo vai para uma pasta que você
escolhe. Não instala nada no Windows e não pede permissão de administrador.

- O Windows pode mostrar **"O Windows protegeu o computador"** porque o arquivo não é assinado: **Mais
  informações** > **Executar assim mesmo**.
- Um antivírus pode parar a compilação ou o jogo, porque o `gt5.exe` é criado no seu PC e nenhum outro PC tem esse
  arquivo exato. Libere a pasta de instalação (não o disco inteiro) e clique em **Try again**. Não desligue o
  antivírus.
- Cópias que já vêm com o jogo não são deste projeto, podem conter qualquer coisa e não podem ser atualizadas.
  Mais: [Is it safe?](SAFETY.md)

<a id="help"></a>

## Ajuda

- Primeiro: [perguntas e respostas](FAQ.md) e os [problemas conhecidos](../STATUS.md#known-problems).
- Perguntar: o [Discord do Workshop](https://discord.gg/xvhGcuD7Kk) (#gt5-help).
- Relatar um problema: o [formulário](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  com o `.zip` de launcher > **?** > **Salvar relatório** (seu nome de usuário e suas pastas são
  tirados do arquivo).
