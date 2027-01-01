// Adaptacao ELF do codigo gerado: sem X86_GAME_CODE, o x86_ops.h do
// SDK nao define X86_WEAK_FUNC (no Windows e alternatename do linker
// PE). Aqui vira alias fraco ELF para o corpo recompilado.
#pragma once
#ifndef __pragma
#define __pragma(x)
#endif
#ifndef X86_WEAK_FUNC
#define X86_WEAK_FUNC(name, impl) \
    extern "C" void name(X86Context& __restrict, unsigned char*) \
        __attribute__((weak, alias(#impl)));
#endif
