;
; Allow the port the MC68881/MC68882 runs on to be configured
;
; Copyright (c) 2026 John Scherer
; SPDX-License-Identifier: MIT
;
; override with -pragma-define:IO_MC68882_BASE_PORT=nn

IFNDEF IO_MC68882_BASE_PORT
   defc IO_MC68882_BASE_PORT = 0x40
ENDIF

   PUBLIC __IO_MC68882_BASE_PORT
   defc __IO_MC68882_BASE_PORT = IO_MC68882_BASE_PORT
