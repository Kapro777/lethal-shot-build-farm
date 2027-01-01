# Lethal Shot — bring-up Android

Estado provado: spike Windows verde (descoberta XDK 4721, recompilação,
compilação Release e smoke na base XboxXBE-Recomp fixada em
`dbf2c24ab890131e5b10d6eb1b70a9022d0cb624`, execução 53023399140).

## O que esta etapa entrega

- `android/` — APK pessoal mínimo instalável: abre em paisagem, mostra
  log na tela (aparelho, ABI, estado nativo), deixa escolher a pasta do
  jogo da cópia do usuário via seletor do Android e guarda a escolha.
  Ainda **não** boota o jogo; nada aqui finge menu/gameplay.
- `spike/` — projeto Windows do spike, reconciliado com a main
  pós-higiene (sem cache/uploads de material derivado).
- Workflow `lethal-android` (arquivo preparado para o dono colar, pois a
  conexão oficial não escreve `.github/workflows/`): runner Windows,
  busca o XBE da store privada, prova scan+recompilação, compila o APK
  arm64 e publica **só na store privada** (`BUILDS_REPO`), sem artefato,
  cache ou log público com material do jogo.

## Bloqueio central conhecido

A camada Android do Black-Android (MIT) não compila contra o SDK atual
trocando só o pin: o SDK virou Windows-only na prática (harness Linux
removido, runtime sem caminhos POSIX, código gerado como DLL PE de
primeiro start). O caminho é reaproveitar o host Android do Black com
créditos + série de patches de portabilidade própria sobre o SDK fixado,
mantendo o código gerado linkado estaticamente no `libmain.so`:

1. Restaurar guards POSIX em memória/threads/boot/disc/dispatch/xnet.
2. `x86_ops.h`: weak/host-api em modelo ELF fora do Windows.
3. Dispatch lendo tabelas `extern "C"` linkadas no `.so`.
4. Lista explícita de fontes do runtime no CMake (sem glob+exclusão).
5. D3D8/DirectSound do SDK (layout 4721), não os do Black (5849).
6. Backend Vulkan do Black adaptado à interface nova (`Copy` com escala).

Provas em ordem: ferramenta → runtime arm64 (objetos) → `libmain.so`
sem jogo → código gerado → boot com assets no aparelho.

## Prova no aparelho (2027-01-01)

Motorola Edge 30, Android 14, app 0.2: `Fatal Frame (USA).iso`
(1.434.189.824 bytes) reconhecido pelo conteúdo como XISO/XDVDFS,
`default.xbe` presente, `Media/` com 1829 arquivos/1.3 GB, title id
`0x54430004`, log "ISO/XISO ACEITO". Cópia certa confirmada no cliente
real; shell ainda não boota.

## Etapa runtime arm64 (0.3)

O `libmain.so` passa a compilar e linkar estaticamente o subconjunto
portátil do runtime do SDK fixado (core/log, core/inflate,
kernel/ordinals, kernel/crypto), com autoteste SHA-1/inflate executado
no aparelho e reportado no log. Memória, threads, disco e dispatch do
SDK ainda são Windows-only e são o próximo bloco de patches POSIX;
código gerado e boot continuam pendentes, sem promessa de menu.

## Assets

O CI só tem o executável. Loading/gameplay exigem a árvore `Media/` da
cópia do Michel no aparelho (pasta escolhida no app) ou decisão dele de
subir para a store privada. Nenhum asset de terceiros entra no projeto.

## Créditos

XboxXBE-Recomp (TGP482, MIT), Black-Android (Rangga Casper, MIT) pela
camada Android de referência, SDL (zlib), glslang, Dear ImGui, toml++ e
Zydis quando entrarem. Sem afiliação com os donos do jogo ou do Xbox.
Skin touch e conteúdo específico de outro título não são reaproveitados.

## Etapa POSIX (0.4)

Memória, threads, disco e dispatch do SDK compilam e linkam no
`libmain.so` com shim Win32→POSIX próprio em
`android/app/src/main/cpp/posix/` (header `win32_shim.h`, porque `windows.h` colide com o Windows SDK no runner; VirtualAlloc→mmap/mprotect,
CreateFileMapping→memfd, CreateThread→pthread, ReadFile overlapped→
pread, LoadLibrary/GetProcAddress→dlopen/dlsym com fallback
RTLD_DEFAULT para as tabelas do código gerado linkado estaticamente).
Junto entram state/objects/guest_time/rtl/files do kernel;
`boot.cpp` (janela Windows) fica fora, com `kernel::g_base` e
`app::ExeDir` definidos no host Android. Autoteste no aparelho:
reserva dos 4 GB guest, commit e escrita/leitura reais. Ainda não
boota: falta ligar o código gerado e o boot até abrir arquivos do ISO.

Correções do print da 0.3: log mostra a versão real via BuildConfig
(antes texto fixo "0.2"); escolha do ISO gravada com `commit()`. A
perda da escolha ao instalar por cima é a assinatura debug nova a
cada build do CI, que força desinstalar e apaga os dados do app;
assinatura estável exige keystore em secret, decisão do dono.


## Log exportável (0.5)

O botão **Salvar/compartilhar log .txt** grava, pelo seletor do Android,
um arquivo `lethal-shot-log-AAAAMMDD-HHMMSS.txt` com versão, aparelho,
Android/ABI, estado nativo e todo o log da sessão, incluindo a validação
do ISO/XISO. O arquivo contém só metadados e linhas de diagnóstico, sem
conteúdo do jogo, e pode ser enviado direto no chat em vez de print. O log
na tela e o `bringup.log` interno continuam existindo.

## Correcao do autoteste (0.6)

Log .txt do Edge 30 na 0.5: ISO aceito, mas autoteste FALHOU sem
detalhe. Causas no shim POSIX: `VirtualFree(MEM_RELEASE, size 0)` nao
fazia munmap, entao a sonda de 4 GB do `mem::Init` continuava mapeada
e os cortes seguintes com MAP_FIXED_NOREPLACE falhavam; e a memoria
fisica usava `tmpfile()`, sem /tmp gravavel para app Android. Correcao:
registro de reservas com munmap real na liberacao, memfd via syscall
(minSdk 29 nao expoe memfd_create) e autoteste detalhado por subteste
(sha1, inflate, memoria guest, commit, escrita/leitura) na linha
nativa do log .txt.

## Boot com codigo gerado (0.7)

Log .txt do Edge 30 na 0.6: autoteste OK completo e ISO aceito.
Nesta etapa o codigo gerado da recompilacao XDK 4721
(`spike/generated/game`, produzido no runner, nunca no repo) compila
para arm64 e linka estaticamente no `libmain.so`, sem DLL PE: tabelas
`X86*` exportadas e resolvidas via RTLD_DEFAULT pelo shim POSIX, com
alias fraco ELF no lugar do alternatename PE. Entram `kernel/boot`,
`kernel/disc` e `kernel/xboxkrnl` do SDK; host Android minimo sem
janela/painel e sem D3D8/Vulkan ainda, entao o guest roda a biblioteca
XDK recompilada e o limite de hardware aparece no log. Ao aceitar o
ISO, o app monta a imagem pelo fd do seletor, le `default.xbe` dela,
inicia a thread do guest e anexa o log do runtime (etapas boot[...],
imports, arquivos abertos) ao log .txt apos 20 s; se o guest derrubar
o processo, a proxima abertura mostra o log da sessao anterior.

## Correcao boot[iso] (0.8)

Log .txt do Edge 30 na 0.7: autoteste OK, ISO aceito,
boot[host/codigo-gerado/tabelas] OK, mas `boot[iso] FALHOU: cannot
open the file`, sem chegar ao entry. Causa: o host passava
`/proc/self/fd/N` para `kernel::Disc::Open`, que reabria o caminho
via `CreateFileW`/`open()`; reabrir `/proc/self/fd/N` resolve para o
caminho real do arquivo, que o scoped storage do Android nega ao app,
pois a permissao do seletor e sobre o fd concedido, nao sobre o
caminho. Correcao no shim POSIX: `CreateFileW` reconhece
`/proc/self/fd/N` e faz `F_DUPFD_CLOEXEC` do fd ja concedido, sem
reabrir pelo caminho; falhas gravam errno e a etapa boot[iso] reporta
errno/strerror e numero do fd, sem caminho real nem conteudo do jogo.

## Modo seguro anti-loop (0.9)
A 0.8 crashou no aparelho ao escolher o ISO e o boot automatico com ISO salvo impedia reabrir. A 0.9 nunca boota automaticamente: validar o ISO so habilita o botao manual de boot. Antes do boot grava marcador persistente; se o processo morrer, a proxima abertura entra em modo seguro, mostra log do runtime e crash.log (sinal, fault_addr, frames) e permite exportar o .txt sem bootar. Handler nativo captura SIGSEGV/SIGBUS/SIGABRT/SIGILL/SIGFPE.

## Filesystem guest / partition0 (0.10)
Log .txt do Edge 30 na 0.9: boot[iso] OK, guest space, title/entry,
libs XDK 4721, dispatch 5172 funcoes, kernel imports 0 missing, entry
thread retorna, thread principal abre CdRom0, links D/T/U, TitleMeta/
Image, XeLoadSection, depois `missing \Device\Harddisk0\partition0`,
HalReturnToFirmware(2) e Exit(0). Modo seguro funcionou. Causa: a
XAPILIB recompilada monta a utility drive lendo a tabela de particoes
em partition0, device que o files.cpp do SDK nao mapeia (so 1..5), e
o HLE xapi.cpp do SDK nao estava linkado no Android. Correcao: linkar
runtime/xdk/xapi.cpp (XMountUtilityDrive cria Z: em Partition5 sem ler
tabela; XInitDevices/XInput* com nenhum pad), compilar copia patchada
de files.cpp com partition0/6/7 mapeadas para pastas do app e criar
E:\TDATA\54430004 e E:\UDATA\54430004 antes do entry. Boot continua
manual, com modo seguro e crash log.

## Crash NV2A / D3D8 HLE (0.11)
Log .txt do Edge 30 na 0.10: modo seguro OK, boot iso/entry OK, sem
linhas do guest apos entry, SIGSEGV fault_addr 0x2fd001804 = guest
0xFD001804, registradores da GPU NV2A. Causa: so o HLE xapi estava
linkado; a biblioteca D3D8 recompilada inicializou o device escrevendo
direto no hardware. Correcao: linkar runtime/xdk/d3d8.cpp do SDK com
backend grafico nulo nosso (null_backend.cpp, Present conta frames,
sem desenho), stubs app::Get/Pace/etc. no host e regiao MMIO
0xFD000000..0x100000000 commitada como dummy gravavel. Crash log
agora traz modulo+offset de cada frame. Boot manual/modo seguro
mantidos; backend Vulkan Android de verdade e o proximo bloco.
