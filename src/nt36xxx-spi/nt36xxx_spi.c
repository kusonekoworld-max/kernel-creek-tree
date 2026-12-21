// SPDX-License-Identifier: GPL-2.0-only
/* creek: single-TU SPI build of the Novatek nt36xxx driver. The vendor Kbuild
 * lists the spi variants as separate objects, but the shared state
 * (ts, nvt_get_fw_pipe, mdata...) is not EXPORT_SYMBOL'd, so modpost rejects
 * the multi-object form. */
#define NVT_NT36XXX_SPI

#include "nt36xxx.c"
#include "nt36xxx_fw_update.c"
#include "nt36xxx_ext_proc.c"
#include "nt36xxx_mp_ctrlram.c"
