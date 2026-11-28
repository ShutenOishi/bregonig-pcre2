#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
  #include <wchar.h>
  typedef wchar_t breg_wchar_t;
  #define BREGEXP_CALL __cdecl
  #define BREGEXP_CALLBACK_CALL __stdcall
  #if defined(BREGONIG_EXPORTS)
    #define BREGEXP_API __declspec(dllexport)
  #elif defined(BREGONIG_STATIC)
    #define BREGEXP_API
  #else
    #define BREGEXP_API __declspec(dllimport)
  #endif
#else
  /* Non-Windows (e.g., Linux test builds): use 16-bit UTF-16 code units directly */
  #if defined(__cplusplus)
    typedef char16_t breg_wchar_t;
  #else
    typedef uint16_t breg_wchar_t;
  #endif
  #define BREGEXP_CALL
  #define BREGEXP_CALLBACK_CALL
  #if defined(__GNUC__) || defined(__clang__)
    #define BREGEXP_API __attribute__((visibility("default")))
  #else
    #define BREGEXP_API
  #endif
#endif

#define BREGEXP_MAX_ERROR_MESSAGE_LEN 80

#if defined(__cplusplus)
static_assert(sizeof(breg_wchar_t) == 2, "breg_wchar_t must be 16-bit UTF-16 code unit");
extern "C" {
#endif

/*
 * BREGEXP_W: ABI-compatible with k-takata/bregonig (bregexp.h) and
 * Sakura Editor 2.4.3 (CBregexpDll2.h).
 *
 * Field order, types, and alignment strictly match the original BREGEXP_W.
 * Internal PCRE2 state is stored in a wrapper struct that embeds BREGEXP_W
 * as its very first member.
 */
typedef struct bregexp {
    const breg_wchar_t*  outp;       /* result string start ptr (subst) */
    const breg_wchar_t*  outendp;    /* result string end ptr (subst) */
    int                  splitctr;   /* split result counter */
    const breg_wchar_t** splitp;     /* split result pointer array */
    intptr_t             rsv1;       /* reserved for external use (x86: 4B, x64/ARM64: 8B) */
    breg_wchar_t*        parap;      /* parameter start ptr, e.g. "s/xxx/yy/gi" */
    breg_wchar_t*        paraendp;   /* parameter end ptr */
    breg_wchar_t*        transtblp;  /* translate table ptr */
    breg_wchar_t**       startp;     /* match string start ptr array [0..nparens] */
    breg_wchar_t**       endp;       /* match string end ptr array [0..nparens] */
    int                  nparens;    /* number of capturing parentheses */
} BREGEXP_W;

typedef int (BREGEXP_CALLBACK_CALL *BCallBackW)(int kind, int value, ptrdiff_t index);

/* Version information */
BREGEXP_API const breg_wchar_t* BREGEXP_CALL BRegexpVersionW(void);

/* Matching APIs */
BREGEXP_API int BREGEXP_CALL BMatchW(
    const breg_wchar_t* str,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

BREGEXP_API int BREGEXP_CALL BMatchExW(
    const breg_wchar_t* str,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

/* Substitution APIs */
BREGEXP_API int BREGEXP_CALL BSubstW(
    const breg_wchar_t* str,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

BREGEXP_API int BREGEXP_CALL BSubstExW(
    const breg_wchar_t* str,
    const breg_wchar_t* targetbegp,
    const breg_wchar_t* target,
    const breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

/* Resource cleanup */
BREGEXP_API void BREGEXP_CALL BRegfreeW(BREGEXP_W* rx);

/*
 * Native delimiter-free bregonig APIs (k-takata/bregonig compatible).
 * Pass raw pattern, replacement, and option strings directly without Perl delimiters.
 */
BREGEXP_API int BREGEXP_CALL BoMatchW(
    const breg_wchar_t* patternp,
    const breg_wchar_t* optionp,
    const breg_wchar_t* strstartp,
    const breg_wchar_t* targetstartp,
    const breg_wchar_t* targetendp,
    int one_shot,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

BREGEXP_API int BREGEXP_CALL BoSubstW(
    const breg_wchar_t* patternp,
    const breg_wchar_t* substp,
    const breg_wchar_t* optionp,
    const breg_wchar_t* strstartp,
    const breg_wchar_t* targetstartp,
    const breg_wchar_t* targetendp,
    BCallBackW callback,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

/*
 * Compatibility stubs required by Sakura Editor's CBregexpDll2::InitDllImp()
 * (RegisterEntries imports BTransW and BSplitW alongside the core 6 APIs).
 */
BREGEXP_API int BREGEXP_CALL BTransW(
    const breg_wchar_t* str,
    breg_wchar_t* target,
    breg_wchar_t* targetendp,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

BREGEXP_API int BREGEXP_CALL BSplitW(
    const breg_wchar_t* str,
    breg_wchar_t* target,
    breg_wchar_t* targetendp,
    int limit,
    BREGEXP_W** rxp,
    breg_wchar_t* msg);

#if defined(__cplusplus)
}
#endif
