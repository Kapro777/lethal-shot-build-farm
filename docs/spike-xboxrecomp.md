# Lethal Shot — spike XboxXBE-Recomp (etapa 2, preparação local)

Arquivos nossos, sem código de jogo, sem assets e sem código gerado.
Nada aqui foi enviado (push) para o GitHub.

## Desenho mínimo

- O workflow roda **na repo pública `Kapro777/lethal-shot-build-farm`**,
  porque é lá que já vivem os secrets existentes (`XBE_REPO`,
  `BUILDS_REPO`, `PORT_BUILD_PAT`). Repo nova (privada ou não) exigiria
  copiar secrets — o `GITHUB_TOKEN` só alcança a própria repo.
- Disparo só manual (`workflow_dispatch`), `permissions: contents: read`,
  sem upload de artefato derivado (exe/código gerado) na repo pública:
  o resultado vai para a store privada existente ou fica só no log
  resumido (contagens, tamanhos, hashes de build).
- SDK fixado num commit que já tem `xdk/4721` (o commit fixado pelo
  Black-Android, `99078b1...`, só tem `xdk/5849` e o `xbe_symbols`
  para com "no signatures for these library builds").
- O XBE vem da store privada pelo mesmo caminho do `build.yml` atual,
  conferido pelo tamanho conhecido (1.773.568 bytes).

## Critério de boot (sem `Media/` no runner)

1. `xbe_symbols` encontra a maioria dos símbolos 4721 (log: found X of Y).
2. `xbe_recomp` + compile geram o `.exe` (Release, clang/Ninja).
3. Smoke de 60 s: log mostra entrada do título, criação do device D3D
   e tentativas de abrir `Media\...` (ou primeiro Swap), sem
   `LayoutMissing` e sem trapping stub antes disso.
4. Tela de loading de verdade exige a árvore `Media/` do disco do
   Michel — fora do runner, rodando o exe ao lado da cópia dele.

## Arquivos

- `.github/workflows/lethal-spike.yml` — workflow manual Windows.
- `spike/` — projeto CMake mínimo (config placeholder, `game_info.cpp`).
- `android/` — esqueleto Gradle da etapa seguinte (sem build ainda).
