/* libtme/threads.c - threads management: */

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

/* includes: */
#include <tme/threads.h>
#include <tme/events.h>
#include <tme/recode.h>

#ifdef TME_THREADS_POSIX
pthread_attr_t *attrp;
#endif

int thread_mode;
tme_rwlock_t tme_rwlock_suspere;

/* use recode if available and defer redispatch if requested: */
#ifndef TME_HAVE_RECODE
tme_uint8_t enable_recode = 0;
#elif defined(WIN32)
tme_uint8_t enable_recode = (TME_RECODE_SIZE_GUEST_MAX >= TME_RECODE_SIZE_128) ? (0) : (TME_RECODE_ENABLE | TME_RECODE_REDISPATCH);
#else
tme_uint8_t enable_recode = TME_RECODE_ENABLE;
#endif

/* a hint to display to use fullscreen mode if available: */
bool enable_fullscreen = false;

tme_time_t tme_thread_def_time() {
#ifdef WIN32
  FILETIME filetime;
  ULARGE_INTEGER _time;
  GetSystemTimeAsFileTime(&filetime);
  _time.u.HighPart = filetime.dwHighDateTime;
  _time.u.LowPart = filetime.dwLowDateTime;
#ifdef TME_HAVE_INT64_T
  return _time.QuadPart;
#else
  return (_time.u.LowPart) | (_time.u.HighPart << 32);
#endif
#elif defined(USE_GETTIMEOFDAY) || !defined(_TME_HAVE_CLOCK_GETTIME)
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec * TME_DEF_FRAC_PER_SEC + tv.tv_usec;
#else
  struct timespec ts;
  clock_gettime(CLOCK_REALTIME, &ts);
  return ts.tv_sec * TME_DEF_FRAC_PER_SEC + ts.tv_nsec;
#endif
}

#if defined(WIN32) || defined(_TME_HAVE_GMTIME_R) || defined(_TME_HAVE_GMTIME_S) || defined(_TME_HAVE_GMTIME)
tme_date_t *tme_time_def_date(tme_time_t time, tme_date_t *date) {
#ifdef WIN32
  FILETIME filetime;
  ULARGE_INTEGER _time;
#ifdef TME_HAVE_INT64_T
  _time.QuadPart = time;
#else
  _time.u.LowPart = time;
  _time.u.HighPart = time >> 32;
#endif
  filetime.dwHighDateTime = _time.u.HighPart;
  filetime.dwLowDateTime = _time.u.LowPart;
  return (FileTimeToSystemTime(&filetime, date)) ? (date) : (NULL);
#else
  time_t sec = TME_TIME_GET_SEC(time);
#ifdef _TME_HAVE_GMTIME_S
  gmtime_s(date, &sec);
  return date;
#elif defined(_TME_HAVE_GMTIME_R)
  return gmtime_r(&sec, date);
#else
  return date = gmtime(&sec);
#endif
#endif
}
#else
#error "No time-to-date function available on system"
#endif

#ifdef tme_thread_rwlock_timedrdlock
int tme_rwlock_timedlock(tme_rwlock_t *l, tme_time_t abstime, int write) { 
  tme_timeout_t timeout;
  int rc = TME_OK;

  tme_get_timeout(abstime, timeout, 0);
  
  _tme_thread_suspended();
  
  if (write)
    rc = tme_thread_op2(rwlock_timedwrlock, &(l)->lock, &timeout);
  else
    rc = tme_thread_op2(rwlock_timedrdlock, &(l)->lock, &timeout);

  _tme_thread_resumed();

  return rc;
}
#endif

#ifdef tme_thread_mutex_timedlock
int tme_mutex_timedlock(tme_mutex_t *m, tme_time_t abstime) {
  tme_timeout_t timeout;
  int rc;

  tme_get_timeout(abstime, timeout, 0);

  _tme_thread_suspended();
  
  rc = tme_thread_op2(mutex_timedlock, m, &timeout);

  _tme_thread_resumed();

  return rc;
}
#endif

int tme_rwlock_rdlock(tme_rwlock_t *l) {
  if((l)->writer == tme_thread_self())
    // simulates deadlock return when current thread has the write lock
    return TME_EDEADLK;

  _tme_thread_suspended();
  _tme_rwlock_rdlock(l);
  _tme_thread_resumed();
  
  /* TODO: insert some kind of timer to interrupt at the end of the timeout */
  return TME_OK;  
}

int tme_rwlock_wrlock(tme_rwlock_t *l) {
  if((l)->writer == tme_thread_self())
    // simulates deadlock return when current thread has the write lock
    return TME_EDEADLK;

  _tme_thread_suspended();
  _tme_rwlock_wrlock(l);

  if(thread_mode & NME_THREADS_ENABLE) (l)->writer = tme_thread_self();
  _tme_thread_resumed();

  return TME_OK;
}

int tme_rwlock_trywrlock(tme_rwlock_t *l) {
  int rc = tme_thread_op(rwlock_trywrlock,&(l)->lock);

  if(rc==TME_OK && thread_mode & NME_THREADS_ENABLE) (l)->writer = tme_thread_self();
  return rc;
}

int tme_rwlock_wrunlock(tme_rwlock_t *l) {
  (l)->writer = 0;
  _tme_rwlock_wrunlock(l);
  return TME_OK;
}

int tme_cond_wait_yield(tme_cond_t *cond, tme_mutex_t *mutex) {
  int rc = TME_OK;
  
  _tme_thread_suspended();

  tme_thread_op2(cond_wait, cond, mutex);

  _tme_thread_resumed();

  return rc;
}

int tme_cond_sleep_yield(tme_cond_t *cond, tme_mutex_t *mutex,
			 tme_time_t sleep) {
  tme_timeout_t timeout;
  int rc = TME_OK;

  tme_get_timeout(sleep, timeout, 1);
  
  _tme_thread_suspended();
  
  tme_thread_opt3(cond_wait_until, cond, mutex, timeout);

  _tme_thread_resumed();

  return rc;
}

/* unconditionally yield this thread: */
void tme_thread_yield(void) {
  if(!tme_thread_cooperative()) return;
  
  _tme_thread_suspended();

#ifdef _tme_thread_yield 
  if(thread_mode & NME_THREADS_ENABLE)
    _tme_thread_yield();
  else
#endif
    tme_fiber_yield();

  _tme_thread_resumed();
}

int tme_thread_sleep_yield(tme_time_t sleep, tme_mutex_t *mutex) { 
  tme_timeout_t timeout;

  if(mutex) tme_mutex_unlock(mutex);

  tme_get_timeout(sleep, timeout, 0);
  
  _tme_thread_suspended();

  tme_thread_opt(sleep, timeout);
  
  if(mutex) tme_thread_op(mutex_lock, mutex);

  _tme_thread_resumed();

  return 0;
}

#ifdef WIN32

struct tme_win32_handle {
  HANDLE handle;
  struct overlapped_io reads;
  struct overlapped_io writes;
  struct rw_handle rw_handle;
};

tme_thread_handle_t win32_stdin;
tme_thread_handle_t win32_stdout;
tme_thread_handle_t win32_stderr;

int
tme_read_queue (tme_thread_handle_t hand, int maxsize)
{
  if (hand->reads.iostate == IOSTATE_INITIAL)
    {
      struct buffer *buf = &hand->reads.buf;
      DWORD len = BLEN(buf);
      BOOL status = TRUE;
      int err;

      /* the overlapped read will signal this event on I/O completion */
      ASSERT (ResetEvent (hand->reads.overlapped.hEvent));

      hand->reads.size = 0;

      if(!len) {
	buf_reset_len(buf);
	len = buf_forward_capacity(buf);
	if(maxsize) 
	  len = TME_MIN(len, maxsize);
	status = ReadFile(
			  hand->handle,
			  BPTR (buf),
			  len,
			  &hand->reads.size,
			  &hand->reads.overlapped
			  );
      }
      
      if (status) /* operation completed immediately? */
	{
	  /* since we got an immediate return, we must signal the event object ourselves */
	  ASSERT (SetEvent (hand->reads.overlapped.hEvent));

	  hand->reads.iostate = IOSTATE_IMMEDIATE_RETURN;
	  hand->reads.status = 0;

	  dmsg (D_WIN32_IO, "WIN32 I/O: TME Read immediate return [%d,%d]",
		(int) len,
		(int) hand->reads.size);   
	  buf_inc_len(buf, hand->reads.size);   
	}
      else
	{
	  err = GetLastError (); 
	  if (err == ERROR_IO_PENDING) /* operation queued? */
	    {
	      hand->reads.iostate = IOSTATE_QUEUED;
	      hand->reads.status = err;
	      dmsg (D_WIN32_IO, "WIN32 I/O: TME Read queued [%d]",
		    (int) len);
	    }
	  else /* error occurred */
	    {
	      struct gc_arena gc = gc_new ();
	      ASSERT (SetEvent (hand->reads.overlapped.hEvent));
	      hand->reads.iostate = IOSTATE_IMMEDIATE_RETURN;
	      hand->reads.status = err;
	      hand->reads.size = 0;
	      dmsg (D_WIN32_IO, "WIN32 I/O: TME Read error [%d] : %s",
		    (int) len,
		    strerror_win32 (status, &gc));
	      gc_free (&gc);
	    }
	}
    }
  return hand->reads.iostate;
}

int
tme_write_queue (tme_thread_handle_t hand, struct buffer *ibuf)
{
  struct buffer *buf = &hand->writes.buf;
  
  if (hand->writes.iostate == IOSTATE_INITIAL)
    {
      BOOL status;
      int err;
 
      /* make a private copy of buf */
      buf_reset_len(buf);
      ASSERT (buf_copy (buf, ibuf));

      /* the overlapped write will signal this event on I/O completion */
      ASSERT (ResetEvent (hand->writes.overlapped.hEvent));

      status = WriteFile(
			 hand->handle,
			 BPTR (buf),
			 BLEN (buf),
			 &hand->writes.size,
			 &hand->writes.overlapped
			 );

      if (status) /* operation completed immediately? */
	{
	  hand->writes.iostate = IOSTATE_IMMEDIATE_RETURN;

	  /* since we got an immediate return, we must signal the event object ourselves */
	  ASSERT (SetEvent (hand->writes.overlapped.hEvent));

	  hand->writes.status = 0;

	  dmsg (D_WIN32_IO, "WIN32 I/O: TME Write immediate return [%d,%d]",
		BLEN (buf),
		(int) hand->writes.size);	       
	}
      else
	{
	  err = GetLastError (); 
	  if (err == ERROR_IO_PENDING) /* operation queued? */
	    {
	      hand->writes.iostate = IOSTATE_QUEUED;
	      hand->writes.status = err;
	      dmsg (D_WIN32_IO, "WIN32 I/O: TME Write queued [%d]",
		    BLEN (buf));
	    }
	  else /* error occurred */
	    {
	      struct gc_arena gc = gc_new ();
	      ASSERT (SetEvent (hand->writes.overlapped.hEvent));
	      hand->writes.iostate = IOSTATE_IMMEDIATE_RETURN;
	      hand->writes.status = err;
	      dmsg (D_WIN32_IO, "WIN32 I/O: TME Write error [%d] : %s",
		    BLEN (buf),
		    strerror_win32 (err, &gc));
	      gc_free (&gc);
	    }
	}
    }
  return hand->writes.iostate;
}

tme_off_t tme_event_seek (HANDLE hand, struct overlapped_io *io, tme_off_t off, int where)
{
  LARGE_INTEGER pos;
  
  switch(where) {
  case TME_SEEK_SET:
    pos.QuadPart = 0;
    break;
  case TME_SEEK_CUR:
    pos.u.LowPart = io->overlapped.Offset;
    pos.u.HighPart = io->overlapped.OffsetHigh;
    break;
  case TME_SEEK_END:
    GetFileSizeEx(hand, &pos);
    break;
  }

  pos.QuadPart += off;
  io->overlapped.Offset = pos.u.LowPart;
  io->overlapped.OffsetHigh = pos.u.HighPart;
 
  return pos.QuadPart;
}

int
tme_finalize (
	      HANDLE h,
	      struct overlapped_io *io,
	      struct buffer *buf)
{
  int ret = -1;
  BOOL status;

  switch (io->iostate)
    {
    case IOSTATE_QUEUED:
      status = GetOverlappedResult(
				   h,
				   &io->overlapped,
				   &io->size,
				   FALSE
				   );
      if (status)
	{
	  /* successful return for a queued operation */
	  buf_inc_len(&io->buf, io->size);
	  if (buf) {
	    ret = TME_MIN(buf_forward_capacity(buf),BLEN(&io->buf));
	    buf_copy_n(buf, &io->buf, ret);
	  } else
	    ret = io->size;
	  tme_event_seek(h, io, ret, TME_SEEK_CUR);
	  io->iostate = IOSTATE_INITIAL;
	  ASSERT (ResetEvent (io->overlapped.hEvent));
	  dmsg (D_WIN32_IO, "WIN32 I/O: TME Completion success [%d]", ret);
	}
      else
	{
	  /* error during a queued operation */
	  ret = -1;
	  if (GetLastError() != ERROR_IO_INCOMPLETE)
	    {
	      /* if no error (i.e. just not finished yet),
		 then DON'T execute this code */
	      io->iostate = IOSTATE_INITIAL;
	      ASSERT (ResetEvent (io->overlapped.hEvent));
	      msg (D_WIN32_IO | M_ERRNO, "WIN32 I/O: TME Completion error");
	    }
	}
      break;

    case IOSTATE_IMMEDIATE_RETURN:
      io->iostate = IOSTATE_INITIAL;
      ASSERT (ResetEvent (io->overlapped.hEvent));
      if (io->status)
	{
	  /* error return for a non-queued operation */
	  SetLastError (io->status);
	  ret = -1;
	  msg (D_WIN32_IO | M_ERRNO, "WIN32 I/O: TME Completion non-queued error");
	}
      else
	{
	  /* successful return for a non-queued operation */
	  if (buf) {
	    ret = TME_MIN(buf_forward_capacity(buf), BLEN(&io->buf));
	    buf_copy_n(buf, &io->buf, ret);
	  } else
	    ret = io->size;
	  tme_event_seek(h, io, ret, TME_SEEK_CUR);
	  dmsg (D_WIN32_IO, "WIN32 I/O: TME Completion non-queued success [%d]", ret);
	}
      break;

    case IOSTATE_INITIAL: /* were we called without proper queueing? */
      SetLastError (ERROR_INVALID_FUNCTION);
      ret = -1;
      dmsg (D_WIN32_IO, "WIN32 I/O: TME Completion BAD STATE");
      break;

    default:
      ASSERT (0);
    }

  if (GetLastError() == ERROR_HANDLE_EOF)
    ret = 0;
  if (buf)
    buf->len = ret;
  return ret;
}

static _tme_inline int
tme_write_win32 (tme_thread_handle_t hand, struct buffer *buf)
{
  int err = 0;
  int status = 0;
  if (overlapped_io_active (&hand->writes))
    {
      status = tme_finalize (hand->handle, &hand->writes, NULL);
      if (status < 0)
	err = GetLastError ();
    }
  tme_write_queue (hand, buf);
  if (status < 0)
    {
      SetLastError (err);
      return status;
    }
  else
    return BLEN (buf);
}

tme_thread_handle_t tme_thread_open(const char *path, int flags) {
  tme_thread_handle_t hand;
  HANDLE handle = CreateFile(path, flags, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, 0);
  size_t size = 65536;

  if(handle == INVALID_HANDLE_VALUE)
    return NULL;
  
  hand = tme_new0(struct tme_win32_handle, 1);

  hand->handle = handle;
  
  CLEAR(hand->reads);
  CLEAR(hand->writes);
  
  /* manual reset event, initially set according to event_state */
  hand->reads.overlapped.hEvent = CreateEvent (NULL, TRUE, FALSE, NULL);
  if(hand->reads.overlapped.hEvent == NULL)
    msg (M_ERR, "Error: overlapped_io_init: CreateEvent failed");

  hand->writes.overlapped.hEvent = CreateEvent (NULL, TRUE, TRUE, NULL);
  if (hand->writes.overlapped.hEvent == NULL)
    msg (M_ERR, "Error: overlapped_io_init: CreateEvent failed");
  
  hand->rw_handle.read = hand->reads.overlapped.hEvent;
  hand->rw_handle.write = hand->writes.overlapped.hEvent;

  hand->reads.buf = alloc_buf(size);
  ASSERT (buf_init (&hand->reads.buf, 0));
  ASSERT (buf_safe (&hand->reads.buf, 0));

  hand->writes.buf = alloc_buf(size);
  ASSERT (buf_init (&hand->writes.buf, 0));
  ASSERT (buf_safe (&hand->writes.buf, 0));
  
  return hand;
}

void tme_thread_close(tme_thread_handle_t hand) {
  if (hand->handle != NULL)
    {
      dmsg (D_WIN32_IO_LOW, "Attempting CancelIO on TAP-Windows adapter");
      if (!CancelIo (hand->handle))
	msg (M_WARN | M_ERRNO, "Warning: CancelIO failed on TAP-Windows adapter");
    }

  dmsg (D_WIN32_IO_LOW, "Attempting close of overlapped read event on TAP-Windows adapter");

  if (hand->reads.overlapped.hEvent)
    {
      if (!CloseHandle (hand->reads.overlapped.hEvent))
	msg (M_WARN | M_ERRNO, "Warning: CloseHandle failed on overlapped I/O event object");
    }

  dmsg (D_WIN32_IO_LOW, "Attempting close of overlapped write event on TAP-Windows adapter");

  if (hand->writes.overlapped.hEvent)
    {
      if (!CloseHandle (hand->writes.overlapped.hEvent))
	msg (M_WARN | M_ERRNO, "Warning: CloseHandle failed on overlapped I/O event object");
    }

  if (hand->handle != NULL)
    {
      dmsg (D_WIN32_IO_LOW, "Attempting CloseHandle on TAP-Windows adapter");
      if (!CloseHandle (hand->handle))
	msg (M_WARN | M_ERRNO, "Warning: CloseHandle failed on TAP-Windows adapter");
    }

  free_buf (&hand->reads.buf);
  free_buf (&hand->writes.buf);
}

tme_off_t tme_thread_seek (tme_thread_handle_t hand, tme_off_t off, int where) {
  tme_event_seek(hand->handle, &hand->reads, off, where);
  return tme_event_seek(hand->handle, &hand->writes, off, where);
}

int tme_read (tme_thread_handle_t hand, void *data, int len)
{
  int sz;
  struct buffer buf;

  if (hand == TME_STD_HANDLE(stdin)) {
    if(!ReadFile(hand->handle, data, len, &sz, NULL))
      return -1;
  }
  else {
    buf_set_write(&buf, data, len);
    sz = tme_finalize (hand->handle, &hand->reads, &buf);
  }
  return sz;
}

int tme_write (tme_thread_handle_t hand, void *data, int len)
{
  int rc;
  struct buffer buf;

  if(hand == TME_STD_HANDLE(stdout) || hand == TME_STD_HANDLE(stderr)) {
    WriteFile(hand->handle, data, len, &rc, NULL);
    if(!rc) rc=-1;
  } else {
    buf_set_read(&buf, data, len);
    rc = tme_write_win32 (hand, &buf);
  }
  return rc;  
}

int
tme_read_console() {
  int i, j;
  BOOL rc;
  HANDLE hand = GetStdHandle(STD_INPUT_HANDLE);
  INPUT_RECORD record[128];
  DWORD numRead = 0;
  
  rc = GetNumberOfConsoleInputEvents(hand, &numRead);
  if(rc && numRead>0) rc = PeekConsoleInput(hand, record, 128, &numRead);
  for(i=0;rc && i<numRead;i++) {
    if(record[i].EventType != KEY_EVENT) {
      // don't care about other console events
      continue;
    }
	
    if(!record[i].Event.KeyEvent.bKeyDown) {
      // really only care about keydown
      continue;
    }
    break;
  }
  //  numRead -= i;
  j = numRead;
  numRead = 0;
  if(rc && i) 
    rc = ReadConsoleInput(hand, record, i, &numRead);
  //    hand->reads.status = (rc) ? (rc) : (GetLastError());
  // if you're setup for ASCII, process this:
  //record.Event.KeyEvent.uChar.AsciiChar

  return (rc) ? (j-numRead) : (-1);
}
#endif // !WIN32

static 
int tme_thread_event_wait(struct tme_event_set *es, const struct timeval *tv, struct event_set_return *out, int outlen, tme_mutex_t *mutex) {
  int rc;
  struct timeval _tv;

  _tv.tv_sec = (tv) ? (tv->tv_sec) : (BIG_TIMEOUT);
  _tv.tv_usec = (tv) ? (tv->tv_usec) : (0);
  
  if(mutex) tme_thread_mutex_unlock(&mutex->thread);
  
  _tme_thread_suspended();
  
  rc = event_wait(es, &_tv, out, outlen);

  if(mutex) tme_thread_mutex_lock(&mutex->thread);

  _tme_thread_resumed();
    
  return rc;
}

void tme_threads_init(int mode) {
  thread_mode=mode;
  if(mode & NME_THREADS_ENABLE) {
#ifdef TME_THREADS_POSIX
    int policy;
    struct sched_param param;
    if(pthread_getschedparam(pthread_self(), &policy, &param) &&
       (policy == SCHED_FIFO)) thread_mode|=NME_THREADS_COOP;
#endif
    /* initialize the runtime event callback handlers: */
    tme_event_set_init = event_set_init;
    tme_event_free = event_free;
    tme_event_reset = event_reset;
    tme_event_del = event_del;
    tme_event_ctl = event_ctl;
    tme_event_wait = tme_thread_event_wait;
#ifdef HAVE_OPENVPN
    tme_tun_set = tun_set;
    tme_socket_set = socket_set;
#endif
  } else
    tme_fiber_threads_init();

  tme_rwlock_init(&tme_rwlock_suspere);

#ifdef WIN32
  win32_stdin = tme_new0(struct tme_win32_handle, 1);
  win32_stdout = tme_new0(struct tme_win32_handle, 1);
  win32_stderr = tme_new0(struct tme_win32_handle, 1);
  win32_stdin->rw_handle.read =
    win32_stdin->handle = GetStdHandle(STD_INPUT_HANDLE);
  win32_stdout->rw_handle.write =
    win32_stdout->handle = GetStdHandle(STD_OUTPUT_HANDLE);
  win32_stderr->rw_handle.write =
    win32_stderr->handle = GetStdHandle(STD_ERROR_HANDLE);
  win32_stdin->reads.overlapped.hEvent =
    win32_stdout->writes.overlapped.hEvent =
    win32_stderr->reads.overlapped.hEvent = NULL;
  win32_stdin->reads.iostate = IOSTATE_IMMEDIATE_RETURN;
#endif
}

/* conditionally yield this thread if the event is not ready: */
int
tme_event_yield(tme_event_t handle, bool read, tme_mutex_t *mutex)
{
  int status = 1;
  struct tme_event_set *es;
  struct event_set_return esr;
  unsigned int flags = (read) ? (EVENT_READ) : (EVENT_WRITE);
#ifdef WIN32
  event_t ev = &handle->rw_handle;

  if(read) tme_read_queue (handle, 0);
#else
  event_t ev = handle;
#endif

  es = tme_event_set_init(&status, EVENT_METHOD_FAST);
  tme_event_reset(es);
  tme_event_ctl(es, ev, flags, 0);
  status = tme_event_wait(es, NULL, &esr, 1, mutex);
  tme_event_free(es);
  
  return status;
}

#ifdef _TME_HAVE_ZLIB
struct tme_zlib_handle  *tme_zlib_open(const char *path, int flags) {
  struct tme_zlib_handle  *hand;
  gzFile handle;
  int fd = open(path, flags);
  char *mode;
  
  if(fd == -1)
    return NULL;
  
  switch(flags) {
  case TME_FILE_RO: mode="rb"; break;
  case TME_FILE_WO: mode="wb"; break;
  case TME_FILE_RW: mode="+"; break;
  default: mode="a"; break;
  }

  handle = gzdopen(fd, mode);

  if(handle == NULL)
    return NULL;
  
  hand = tme_new0(struct tme_zlib_handle, 1);
  hand->fd = fd;
  hand->handle = handle;
  return hand;
}

#endif // HAVE_ZLIB
