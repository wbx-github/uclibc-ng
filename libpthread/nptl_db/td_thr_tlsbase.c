/* Locate TLS data for a thread.
   Copyright (C) 2003, 2006, 2007 Free Software Foundation, Inc.
   This file is part of the GNU C Library.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <http://www.gnu.org/licenses/>.  */

#include "thread_dbP.h"
#include <ldsodefs.h>

/* The slotinfo entry of MODID, from the dynamic loader's list, into
   *SLOTINFO.  */
static td_err_e
dtv_slotinfo (td_thragent_t *ta, unsigned long int modid,
	      psaddr_t *slotinfo)
{
  td_err_e err;
  psaddr_t slot, temp;
  size_t slbase = 0;

  /* In ld.so, or in a static program itself, not in libpthread: look in
     any module, as glibc does.  */
  if (ta->ta_addr__dl_tls_dtv_slotinfo_list == 0
      && td_mod_lookup (ta->ph, NULL, SYM__dl_tls_dtv_slotinfo_list,
			&ta->ta_addr__dl_tls_dtv_slotinfo_list) != PS_OK)
    return TD_ERR;
  err = _td_fetch_value (ta, ta->ta_var__dl_tls_dtv_slotinfo_list,
			 SYM_DESC__dl_tls_dtv_slotinfo_list, 0,
			 ta->ta_addr__dl_tls_dtv_slotinfo_list, &slot);
  if (err != TD_OK)
    return err;

  while (slot != 0)
    {
      err = DB_GET_FIELD (temp, ta, slot, dtv_slotinfo_list, len, 0);
      if (err != TD_OK)
	return err;
      size_t len = (uintptr_t) temp;

      if (modid < slbase + len)
	break;

      slbase += len;
      err = DB_GET_FIELD (temp, ta, slot, dtv_slotinfo_list, next, 0);
      if (err != TD_OK)
	return err;
      slot = temp;
    }

  if (slot == 0)
    return TD_ERR;

  return DB_GET_FIELD_ADDRESS (*slotinfo, ta, slot, dtv_slotinfo_list,
			       slotinfo, modid - slbase);
}

td_err_e
td_thr_tlsbase (const td_thrhandle_t *th,
		unsigned long int modid,
		psaddr_t *base)
{
  td_err_e err;
  psaddr_t dtv, dtvslot, dtvptr, pd, temp, slot, map;

  if (modid < 1)
    return TD_NOTLS;

  pd = th->th_unique;
  if (pd == 0)
    {
      /* This is the fake handle for the main thread before libpthread
	 initialization.  We are using 0 for its th_unique because we can't
	 trust that its thread register has been initialized.  But we need
	 a real pointer to have any TLS access work.  In case of dlopen'd
	 libpthread, initialization might not be for quite some time.  So
	 try looking up the thread register now.  Worst case, it's nonzero
	 uninitialized garbage and we get bogus results for TLS access
	 attempted too early.  Tough.  */

      td_thrhandle_t main_th;
      err = __td_ta_lookup_th_unique (th->th_ta_p, ps_getpid (th->th_ta_p->ph),
				      &main_th);
      if (err == 0)
	pd = main_th.th_unique;
      if (pd == 0)
	return TD_TLSDEFER;
    }

  /* The module and the DTV generation that knows it.  */
  err = dtv_slotinfo (th->th_ta_p, modid, &temp);
  if (err != TD_OK)
    return err;
  err = DB_GET_STRUCT (slot, th->th_ta_p, temp, dtv_slotinfo);
  if (err != TD_OK)
    return err;
  err = DB_GET_FIELD_LOCAL (map, th->th_ta_p, slot, dtv_slotinfo, map, 0);
  if (err != TD_OK)
    return err;
  if (map == 0)
    return TD_ERR;
  err = DB_GET_FIELD_LOCAL (temp, th->th_ta_p, slot, dtv_slotinfo, gen, 0);
  if (err != TD_OK)
    return err;
  size_t modgen = (uintptr_t) temp;

  /* Get the DTV pointer from the thread descriptor.  */
  err = DB_GET_FIELD (dtv, th->th_ta_p, pd, pthread, dtvp, 0);
  if (err != TD_OK)
    return err;

  /* Its generation, in dtv[0].counter.  */
  err = DB_GET_FIELD_ADDRESS (temp, th->th_ta_p, dtv, dtv, dtv, 0);
  if (err != TD_OK)
    return err;
  err = DB_GET_FIELD (temp, th->th_ta_p, temp, dtv_t, counter, 0);
  if (err != TD_OK)
    return err;

  if ((uintptr_t) temp >= modgen)
    {
      /* Find the corresponding entry in the DTV.  */
      err = DB_GET_FIELD_ADDRESS (dtvslot, th->th_ta_p, dtv, dtv, dtv, modid);
      if (err != TD_OK)
	return err;

      /* Extract the TLS block address from that DTV slot.  */
      err = DB_GET_FIELD (dtvptr, th->th_ta_p, dtvslot, dtv_t, pointer_val, 0);
      if (err != TD_OK)
	return err;

      /* An odd value is TLS_DTV_UNALLOCATED: not set up for this
	 thread yet.  */
      if (((uintptr_t) dtvptr & 1) == 0)
	{
	  *base = dtvptr;
	  return TD_OK;
	}
    }

  /* The thread has not reached the module through __tls_get_addr, but
     a module in the static TLS block is there all the same.  */
  err = DB_GET_FIELD (temp, th->th_ta_p, map, link_map, l_tls_offset, 0);
  if (err != TD_OK)
    return err;
  ptrdiff_t tlsoff = (uintptr_t) temp;

  if (tlsoff == NO_TLS_OFFSET || tlsoff == FORCED_DYNAMIC_TLS_OFFSET)
    return TD_TLSDEFER;

#if defined(TLS_TCB_AT_TP)
  *base = (char *) pd - tlsoff;
#elif defined(TLS_DTV_AT_TP)
  *base = (char *) pd + tlsoff + TLS_PRE_TCB_SIZE;
#else
# error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
#endif
  return TD_OK;
}
