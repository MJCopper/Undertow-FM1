/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
/* SMK retains its independent VM layout. FM-1 reclaims 32 former sample sectors. */
#if BOARD_SMK37
#define PROJECT_SLOTS 4u
#else
#define PROJECT_SLOTS 20u
#endif
