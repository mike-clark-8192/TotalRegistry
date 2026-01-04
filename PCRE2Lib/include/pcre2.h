/*
 * Thin wrapper to provide a stable "pcre2.h" include name for the PCRE2
 * submodule, which ships pcre2.h as pcre2.h.generic/pcre2.h.in.
 *
 * Consumers must define PCRE2_CODE_UNIT_WIDTH (16) before including this file.
 */

#pragma once

#include "pcre2.h.generic"

