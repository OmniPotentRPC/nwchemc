C     Restore the memory stack, the global arrays and the files of a
C     calculation that left through errquit. The mark and the array list
C     are taken once NWChem has started. A later failure chops back to
C     that mark and destroys arrays that were not in the list.
C
C     Global Arrays numbers handles as slot minus GA_OFFSET (1000) and
C     allows MAX_ARRAYS (32768) slots. Those two values are
C     globalp.h and gaconfig.h in the Global Arrays this NWChem builds.
C     ga_valid_handle returns false outside that range.
      subroutine nwchemc_remember_rtdb(rtdb)
      implicit none
      integer rtdb
      integer saved
      common /nwchemc_rtdb_save/ saved
      save /nwchemc_rtdb_save/
      saved = rtdb
      return
      end

      integer function nwchemc_remembered_rtdb()
      implicit none
      integer saved
      common /nwchemc_rtdb_save/ saved
      save /nwchemc_rtdb_save/
      nwchemc_remembered_rtdb = saved
      return
      end

      integer function nwchemc_list_gas(handles, maxn)
      implicit none
#include "global.fh"
      integer handles(*)
      integer maxn
      integer h, n
      integer ga_lo, ga_hi
      parameter (ga_lo=-1000, ga_hi=31767)
      n = 0
      do h = ga_lo, ga_hi
         if (ga_valid_handle(h)) then
            n = n + 1
            if (n .le. maxn) handles(n) = h
         endif
      enddo
      if (n .gt. maxn) then
         nwchemc_list_gas = -1
      else
         nwchemc_list_gas = n
      endif
      return
      end

C     The calling program can have units and files of its own. Note which
C     ones are there before a calculation, so that a failure takes away
C     only what the calculation opened and wrote.
      subroutine nwchemc_note_open_files
      implicit none
#include "cfileprefix.fh"
      integer i
      integer*4 which
      external nwchemc_note_files
      logical was_open(199)
      common /nwchemc_open_units/ was_open
      save /nwchemc_open_units/
      do i = 1, 199
         inquire(unit=i, opened=was_open(i))
      enddo
      which = 0
      call nwchemc_note_files(which, scratch_dir, file_prefix)
      which = 1
      call nwchemc_note_files(which, permanent_dir, file_prefix)
      return
      end

C     A unit can be on a file that NWChem only reads, such as one of the
C     basis library, so it is closed without delete.
      subroutine nwchemc_drop_open_files
      implicit none
#include "cfileprefix.fh"
      integer i
      integer*4 which
      logical opened
      character*256 rtdb_name
      external util_file_name, nwchemc_drop_files
      logical was_open(199)
      common /nwchemc_open_units/ was_open
      save /nwchemc_open_units/
      do i = 1, 199
         inquire(unit=i, opened=opened)
         if (opened .and. .not. was_open(i)) close(i, err=20)
   20    continue
      enddo
      call util_file_name('nwchemc_embed', .true., .false., rtdb_name)
      which = 0
      call nwchemc_drop_files(which, file_prefix, rtdb_name)
      which = 1
      call nwchemc_drop_files(which, file_prefix, rtdb_name)
      return
      end

C     NWChem keeps counts and flags of what is in progress, and errquit
C     leaves them as they are. It has room for a handful of open geometries
C     and basis sets and for a few print levels, and it starts restricted
C     Hartree-Fock once at a time. While it reads input, the database is
C     open to one rank, and the input reader counts the files it has put
C     aside. The integrals and the grid stay in caches that only the end of
C     a run drops: the next one would take those of another molecule. None
C     of this outlives a calculation. util_print_pop at the outermost level
C     calls errquit, which does nothing during the cleanup.
      subroutine nwchemc_drop_progress(rtdb)
      implicit none
#include "nwc_const.fh"
#include "basdeclsP.fh"
#include "basP.fh"
#include "geomP.fh"
#include "crohf.fh"
#include "rtdb.fh"
      integer rtdb
      integer i, max_print
      parameter (max_print=16)
      integer*4 one
      logical status, bas_do_destroy, geom_destroy, int2e_file_close
      external bas_do_destroy, geom_destroy, int2e_file_close
      external util_print_pop, int_1e_uncache_ga
      external nwchemc_guard_set_cleaning
C     Both are in inpP.fh, which NWChem does not export.
      integer include_level, save_level
      common /inp_include_info/ include_level
      common /inp_save_data/ save_level
      do i = 1, max_print
         call util_print_pop
      enddo
      one = 1
      call nwchemc_guard_set_cleaning(one)
      crohf_init_flag = -1
      include_level = 0
      save_level = 0
      call int_1e_uncache_ga
      status = int2e_file_close(.false.)
      call nwchemc_drop_grid
      status = rtdb_parallel(.true.)
      call nwchemc_reset_geom_hold(rtdb)
C     A basis refers to its geometry.
      do i = 1, nbasis_bsmx
         if (bsactive(i))
     $      status = bas_do_destroy(i - Basis_Handle_Offset)
      enddo
      do i = 1, max_geom
         if (active(i)) status = geom_destroy(i)
      enddo
      return
      end

      subroutine nwchemc_drop_grid
      implicit none
#include "cgridfile.fh"
      logical status, grid_file_close
      external grid_file_close, grid_closecache
      call grid_closecache
      if (file_opened) status = grid_file_close(.false.)
      oreopen = .false.
      return
      end

      subroutine nwchemc_guard_recover
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "cfileprefix.fh"
      integer max_handle
      parameter (max_handle=4096)
      integer now_ga(4096)
      integer n_now, i, j, h, known, rtdb, ok, kind
      integer nwchemc_list_gas, nwchemc_remembered_rtdb
      integer*4 kind4, one, zero, inpar, hit
      integer*4 nwchemc_guard_active_kind, nwchemc_in_parallel
      integer*4 nwchemc_guard_cleanup_hit
      external nwchemc_guard_active_kind, nwchemc_in_parallel
      external nwchemc_guard_cleanup_hit
      external nwchemc_runtime_mark_dead, nwchemc_guard_set_cleaning
      external nwchemc_forget_applied_config
      logical status
      integer b_mark, b_k, b_have, b_n
      integer b_ga(4096)
      common /nwchemc_guard_base/ b_mark, b_k, b_have, b_n, b_ga
      save /nwchemc_guard_base/

      kind4 = nwchemc_guard_active_kind()
      kind = kind4
C     Startup has no stack mark yet. Do not ask Global Arrays how many
C     ranks it has until it has been initialized.
      if (kind .eq. 1) then
         call nwchemc_runtime_mark_dead
         return
      endif
      inpar = nwchemc_in_parallel()
C     More than one rank, or an OpenMP region, has no single stack to
C     put back. Refuse later calculations instead of freeing memory
C     another rank or thread still uses.
      if (ga_nnodes() .gt. 1 .or. inpar .ne. 0 .or. b_have .eq. 0) then
         call nwchemc_runtime_mark_dead
         return
      endif
      one = 1
      call nwchemc_guard_set_cleaning(one)
      rtdb = nwchemc_remembered_rtdb()
      call nwchemc_drop_progress(rtdb)
      if (.not. ma_chop_stack(b_mark)) then
         call nwchemc_runtime_mark_dead
         zero = 0
         call nwchemc_guard_set_cleaning(zero)
         return
      endif
      if (.not. ma_push_get(mt_int, 1, 'nwchemc_base', b_mark,
     $     b_k)) then
         b_have = 0
         call nwchemc_runtime_mark_dead
         zero = 0
         call nwchemc_guard_set_cleaning(zero)
         return
      endif
      n_now = nwchemc_list_gas(now_ga, max_handle)
      if (n_now .lt. 0) then
         call nwchemc_runtime_mark_dead
         zero = 0
         call nwchemc_guard_set_cleaning(zero)
         return
      endif
      do i = 1, n_now
         h = now_ga(i)
         known = 0
         do j = 1, b_n
            if (b_ga(j) .eq. h) known = 1
         enddo
         if (known .eq. 0) then
            status = ga_destroy(h)
            if (.not. status) call nwchemc_runtime_mark_dead
         endif
      enddo
      call nwchemc_drop_open_files
      call nwchem_legacy_reset_rtdb(rtdb, ok)
      call nwchemc_remember_rtdb(rtdb)
      call nwchemc_forget_applied_config
      hit = nwchemc_guard_cleanup_hit()
      zero = 0
      call nwchemc_guard_set_cleaning(zero)
      if (hit .ne. 0 .or. ok .ne. 0) call nwchemc_runtime_mark_dead
      return
      end

C     The blank common above has to be the storage the baseline writes.
C     Rebuild baseline on top of that common. The first copy of the
C     subroutine used its own save and would not be visible here, so
C     baseline is this entry point's twin below.

      subroutine nwchemc_take_baseline(ok)
      implicit none
#include "mafdecls.fh"
      integer ok
      integer nwchemc_list_gas
      integer b_mark, b_k, b_have, b_n
      integer b_ga(4096)
      integer max_handle
      parameter (max_handle=4096)
      common /nwchemc_guard_base/ b_mark, b_k, b_have, b_n, b_ga
      save /nwchemc_guard_base/
      ok = -1
      if (b_have .ne. 0) then
         ok = 0
         return
      endif
      if (.not. ma_push_get(mt_int, 1, 'nwchemc_base', b_mark,
     $     b_k)) return
      b_n = nwchemc_list_gas(b_ga, max_handle)
      if (b_n .lt. 0) return
      b_have = 1
      ok = 0
      return
      end

      subroutine nwchemc_count_runtime(n_ga, ma_left)
      implicit none
#include "mafdecls.fh"
      integer n_ga, ma_left
      integer nwchemc_list_gas
      integer handles(4096)
      integer max_handle
      parameter (max_handle=4096)
      n_ga = nwchemc_list_gas(handles, max_handle)
      ma_left = ma_inquire_stack(mt_dbl)
      return
      end

      subroutine nwchemc_note_task_false(rtdb, fallback, errmsg)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "cfileprefix.fh"
#include "inp.fh"
      integer rtdb, ok
      character*(*) fallback, errmsg
      logical converged, saw
      external nwchemc_forget_applied_config
      saw = .false.
      converged = .true.
      if (rtdb_get(rtdb, 'scf:converged', mt_log, 1, converged)) then
         if (.not. converged) saw = .true.
      endif
      converged = .true.
      if (rtdb_get(rtdb, 'dft:converged', mt_log, 1, converged)) then
         if (.not. converged) saw = .true.
      endif
      converged = .true.
      if (rtdb_get(rtdb, 'sodft:converged', mt_log, 1, converged)) then
         if (.not. converged) saw = .true.
      endif
      if (saw) then
         errmsg = 'Calculation failed to converge'
      else
         errmsg = fallback
      endif
      call nwchemc_drop_open_files
      call nwchem_legacy_reset_rtdb(rtdb, ok)
      call nwchemc_remember_rtdb(rtdb)
      call nwchemc_forget_applied_config
      return
      end

      integer function nwchemc_guard_snapshot(kind)
      implicit none
      integer kind
      integer*4 dead4, k4
      integer*4 nwchemc_runtime_dead
      external nwchemc_runtime_dead, nwchemc_guard_set_kind
      dead4 = nwchemc_runtime_dead()
      if (dead4 .ne. 0) then
         nwchemc_guard_snapshot = -1
         return
      endif
      k4 = kind
      call nwchemc_guard_set_kind(k4)
      if (kind .eq. 2) call nwchemc_note_open_files
      nwchemc_guard_snapshot = 0
      return
      end
