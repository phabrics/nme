/* $Id: threads.h,v 1.10 2010/06/05 19:36:35 fredette Exp $ */

/* tme/threads-glib.h - header file for GLib threads: */

/*
 * Copyright (c) 2015 Ruben Agin
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. All advertising materials mentioning features or use of this software
 *    must display the following acknowledgement:
 *      This product includes software developed by Matt Fredette.
 * 4. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT,
 * INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
 * STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */
#include <glib.h>

#define TME_THREADS_PREEMPTIVE		(TRUE)

/* read/write locks. */
typedef GRWLock tme_thread_rwlock_t;

#define tme_thread_rwlock_init g_rw_lock_init
#define tme_thread_rwlock_destroy g_rw_lock_clear
#define tme_thread_rwlock_rdlock g_rw_lock_reader_lock
#define tme_thread_rwlock_wrlock g_rw_lock_writer_lock
#define tme_thread_rwlock_rdunlock g_rw_lock_reader_unlock
#define tme_thread_rwlock_wrunlock g_rw_lock_writer_unlock
#define tme_thread_rwlock_tryrdlock(l) (g_rw_lock_reader_trylock(l) ? (TME_OK) : (TME_EBUSY))
#define tme_thread_rwlock_trywrlock(l) (g_rw_lock_writer_trylock(l) ? (TME_OK) : (TME_EBUSY))

/* mutexes. */
typedef GMutex tme_thread_mutex_t;
#define tme_thread_mutex_init g_mutex_init
#define tme_thread_mutex_destroy g_mutex_clear
#define tme_thread_mutex_lock g_mutex_lock
#define tme_thread_mutex_trylock(m) (g_mutex_trylock(m) ? (TME_OK) : (TME_EBUSY))
#define tme_thread_mutex_unlock g_mutex_unlock

/* conditions: */
typedef GCond tme_thread_cond_t;
#define tme_thread_cond_init g_cond_init
#define tme_thread_cond_destroy g_cond_clear
#define tme_thread_cond_wait g_cond_wait
#define tme_thread_cond_wait_until g_cond_wait_until
#define tme_thread_cond_notifyTRUE g_cond_broadcast
#define tme_thread_cond_notifyFALSE g_cond_signal

/* deadlock sleeping: */
#define TME_THREAD_TIMEDLOCK		(0)
#define TME_THREAD_DEADLOCK_SLEEP	abort

/* time: */
#ifdef TME_FRAC_PER_SEC
#error "Multiple conflicting thread models defined in glib"
#else
/*#ifdef G_NSEC_PER_SEC
#define TME_FRAC_PER_SEC G_NSEC_PER_SEC
#define tme_thread_time g_get_real_time_ns
#else */
#define TME_FRAC_PER_SEC G_USEC_PER_SEC
#define tme_thread_time g_get_real_time
//#endif
#endif

typedef gint64 tme_thread_time_t;

static _tme_inline void tme_thread_get_timeout(tme_time_t sleep, tme_thread_time_t *timeout, int abs) {
  if(abs) sleep += tme_thread_time();
  *(timeout) = (sleep) / (TME_FRAC_PER_SEC / 1000000);
}

/* date handling: */
typedef GDateTime tme_date_t;
#define TME_DATE_MSEC(date) (g_date_time_get_microsecond(date) * 1000)
#define TME_DATE_SEC g_date_time_get_second
#define TME_DATE_MIN g_date_time_get_minute
#define TME_DATE_HOUR g_date_time_get_hour
#define TME_DATE_WDAY g_date_time_get_day_of_week
#define TME_DATE_MDAY g_date_time_get_day_of_month
#define TME_DATE_MONTH g_date_time_get_month
#define TME_DATE_YEAR g_date_time_get_year

/* NB: returned date needs to be freed by calling g_date_time_unref(date): */
#define tme_time_get_date(time) g_date_time_new_from_unix_utc_usec(time)
#define tme_date_unref g_date_time_unref

/* threads: */
typedef gpointer _tme_thret;
typedef GThreadFunc tme_thread_t;
typedef GThread *tme_thread_threadid_t, *_tme_threadid_t;

#define tme_thread_new g_thread_new
#define tme_thread_join g_thread_join
#define tme_thread_self g_thread_self

/* sleeping: */
#define tme_thread_sleep g_usleep
