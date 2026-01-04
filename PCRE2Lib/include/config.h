/* config.h for TotalRegistry static PCRE2-16 build (PCRE2 10.47)
 *
 * This is a minimal configuration header used to build the PCRE2 core library
 * from the PCRE2 submodule without requiring a CMake/autotools configure step.
 */

#pragma once

/* Platform */
#define HAVE_WINDOWS_H 1

/* Library variants */
#define SUPPORT_PCRE2_16 1
#define SUPPORT_UNICODE 1

/* Export control (static link) */
#define PCRE2_EXPORT

/* Defaults (match upstream defaults for 10.47) */
#define LINK_SIZE 2
#define HEAP_LIMIT 20000000
#define MATCH_LIMIT 10000000
#define MATCH_LIMIT_DEPTH MATCH_LIMIT
#define MAX_VARLOOKBEHIND 255
#define NEWLINE_DEFAULT 2
#define PARENS_NEST_LIMIT 250
#define PCRE2GREP_BUFSIZE 20480
#define PCRE2GREP_MAX_BUFSIZE 1048576

#define MAX_NAME_SIZE 128
#define MAX_NAME_COUNT 10000

