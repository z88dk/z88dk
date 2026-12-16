//-----------------------------------------------------------------------------
// Z80 assembler
// Copyright (C) Paulo Custodio, 2011-2026
// License: The Artistic License 2.0, http://www.perlfoundation.org/artistic_license_2_0
//-----------------------------------------------------------------------------

#pragma once

#include "const_symbols.h"
#include "cpu.h"
#include "float.h"
#include "model.h"
#include "options.h"

bool parse_source_file(const char* filename,
                       CpuType cpu_type, FloatType float_type,
                       ConstSymbol* const_symbols,
                       FileEntry* includes,
                       Module** module_out);
