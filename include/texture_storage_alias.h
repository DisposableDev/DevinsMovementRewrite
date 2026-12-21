#ifndef TEXTURE_STORAGE_ALIAS_H
#define TEXTURE_STORAGE_ALIAS_H

#define TEXTURE_STORAGE_NAME_(symbol) #symbol
#define TEXTURE_STORAGE_NAME(symbol) TEXTURE_STORAGE_NAME_(symbol)

// Keep both model-local names for a single byte-identical texture payload.
#define TEXTURE_STORAGE_ALIAS(symbol, target)                                                          \
    static __typeof__(target) symbol __attribute__((alias(TEXTURE_STORAGE_NAME(target))))

// Name a texture from a separate, simultaneously resident bank.
#define TEXTURE_BANK_REF(symbol, target)                                                               \
    extern const Texture symbol[] __asm__(TEXTURE_STORAGE_NAME(target))

#endif
