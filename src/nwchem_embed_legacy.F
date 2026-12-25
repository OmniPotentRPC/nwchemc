C     nwchem_embed_legacy.F - thin NWChem F77/rtdb/ga/geom/bas calls only.
C     Called from nwchem_embed_c_api.f90 (bind(C)). Fixed-form required for
C     NWChem #include headers. MA sizes come from NWChem Memory_Defaults
C     (env / .nwchemrc), not embed-local constants.

      subroutine nwchem_legacy_init(rtdb, ok, owns_mpi)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "cfileprefix.fh"
      integer rtdb, ok, owns_mpi
      logical status
      character*256 rtdb_name
      integer stack, heap, global, total
      character*1 tsrc, hsrc, ssrc, gsrc
      integer g_init
      external memory_defaults, util_file_name
      external util_set_default_scratch_dir
      external util_set_default_permanent_dir
      external util_file_prefix_set, util_file_info_rtdb
      external util_blas_set_num_threads, rtdb_init, nxtask_init
      save g_init
      data g_init /0/
      ok = -1
      rtdb = -1
      owns_mpi = 0
      if (g_init .eq. 0) then
C        Host may already have MPI_Init (C driver / mpirun). Only start MPI
C        from Fortran when embed owns the process (matches in-process embed).
         call nwchemc_mpi_start_if_needed(owns_mpi)
C        Same path as nwchem.F when no input "memory" directive: defaults
C        from environment / .nwchemrc / compiled-in limits.
         tsrc = 'N'
         hsrc = 'N'
         ssrc = 'N'
         gsrc = 'N'
         call memory_defaults(total, tsrc, heap, hsrc, stack,
     $        ssrc, global, gsrc)
C        Match nwchem.F order: GA limited init, then MA (GA may use MA).
C        Memory is user-controlled: NWCHEM_MEMORY_TOTAL/_HEAP/_STACK/_GLOBAL
C        (words) or .nwchemrc. Only fill zeros if nothing configured.
C        Enforce CLI-scale minima even if memory_defaults / .nwchemrc already
C        set small non-zero values (e.g. 4e6/8e6). Classic CCSD(T) triples on
C        H2/STO-3G abort in ga_get on X oper with tiny global (~8e6 doubles);
C        stock CLI uses ~5.2e7 global / ~2.6e7 heap.
         if (stack .lt. 4000000) stack = 4000000
         if (heap .lt. 26214394) heap = 26214394
         if (global .lt. 52428800) global = 52428800
C        Match nwchem.F: ga_initialize_ltd(global) then ma_init (not bare
C        ga_initialize + optional ga_set_memory_limit). Wrong order/limits
C        make classic CCSD(T) triples ga_access on X oper fault on H2/STO-3G.
         call ga_initialize_ltd(ma_sizeof(mt_dbl, global, mt_byte))
         if (ga_uses_ma()) then
            if (.not. ma_init(mt_dbl, stack, heap + global)) return
         else
            if (.not. ma_init(mt_dbl, stack, heap)) return
         endif
c        Match nwchem.F: 64-byte MA alignment (ma_set_numalign(6)).
         if (.not. ma_set_numalign(6)) return
         call util_blas_set_num_threads(1)
C        NWChem file prefix / scratch / permanent (env: NWCHEM_SCRATCH_DIR,
C        NWCHEM_PERMANENT_DIR, or .nwchemrc; else CWD). No embed-local paths.
         call util_file_prefix_set('nwchemc')
         call util_set_default_scratch_dir(scratch_dir)
         call util_set_default_permanent_dir(permanent_dir)
         g_init = 1
      endif
      if (g_init .lt. 0) return
C     RTDB in permanent/scratch via util_file_name (needs dirs above).
      call util_file_name('nwchemc_embed', .true., .false., rtdb_name)
      status = rtdb_open(rtdb_name, 'empty', rtdb)
      if (.not. status) then
         rtdb = -1
         return
      endif
      call util_file_info_rtdb(rtdb)
      call util_set_rtdb_state(rtdb, .true., .false.,
     $     .false.)
      call geom_hnd_parallel(.true.)
      call nxtask_init(rtdb)
      call nwchemc_remember_rtdb(rtdb)
      ok = 0
      return
      end

      subroutine nwchem_legacy_reset_rtdb(rtdb, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "cfileprefix.fh"
      integer rtdb, ok
      logical status, restart_ccsd
      character*256 rtdb_name
      external util_file_name
      external util_file_info_rtdb
      external util_file_prefix_set
      external util_set_default_scratch_dir
      external util_set_default_permanent_dir
      external nxtask_init
      ok = -1
      if (rtdb .ge. 0) then
C        The database holds the only reference to the open geometry.
         call nwchemc_reset_geom_hold(rtdb)
         status = rtdb_close(rtdb, 'delete')
         if (.not. status) return
         rtdb = -1
      endif
      call util_file_prefix_set('nwchemc')
      call util_set_default_scratch_dir(scratch_dir)
      call util_set_default_permanent_dir(permanent_dir)
      call util_file_name('nwchemc_embed', .true., .false., rtdb_name)
      status = rtdb_open(rtdb_name, 'empty', rtdb)
      if (.not. status) then
         rtdb = -1
         return
      endif
      call util_file_info_rtdb(rtdb)
      call util_set_rtdb_state(rtdb, .true., .false.,
     $     .false.)
      call geom_hnd_parallel(.true.)
      call nxtask_init(rtdb)
C     NWChem starts a CCSD run from the amplitude file of the run before
C     it, and all runs here share one file name. A second run at one
C     geometry reaches a residual of zero, NWChem divides by it in the
C     DIIS step and stores NaN, and every later run starts from NaN.
C     Start from the MP2 amplitudes. The input is read after this and
C     may set ccsd:restart again.
      restart_ccsd = .false.
      status = rtdb_put(rtdb, 'ccsd:restart', mt_log, 1,
     $     restart_ccsd)
      if (.not. status) return
      call nwchemc_remember_rtdb(rtdb)
C     The directories can be new, and the input is read after this.
      call nwchemc_note_open_files
      ok = 0
      return
      end

      subroutine nwchem_legacy_finalize(rtdb, owns_mpi, ok)
      implicit none
#include "global.fh"
#include "rtdb.fh"
      integer rtdb, owns_mpi, ok
      integer*4 ierr4, flag4
      logical status
      ok = 0
      if (rtdb .ge. 0) then
         status = rtdb_close(rtdb, 'delete')
         if (.not. status) ok = -1
         rtdb = -1
      endif
      if (ga_initialized()) then
         call ga_sync()
         call ga_terminate()
      endif
      if (owns_mpi .ne. 0) then
         flag4 = 0
         ierr4 = 0
         call mpi_finalized(flag4, ierr4)
         if (flag4 .eq. 0) call mpi_finalize(ierr4)
      endif
      return
      end

C     NWChem's task driver loads the constraints and the point charges of
C     the input before it calls a task routine. The task routines do not
C     load them, so every direct call to one goes through here.
      logical function nwchemc_run_task(rtdb, task_routine)
      implicit none
#include "rtdb.fh"
      integer rtdb
      logical task_routine
      external task_routine
      logical with_constraints, with_charges, ok, ignore
      character*255 charges
      external cons_active, cons_init, cons_end, bq_init, bq_end
      logical cons_active, bq_init, bq_end

      with_constraints = cons_active(rtdb)
      if (with_constraints) call cons_init(rtdb)
      with_charges = rtdb_cget(rtdb, 'bq', 1, charges)
      ok = .true.
      if (with_charges) ok = bq_init(rtdb)

      if (ok) ok = task_routine(rtdb)

      if (with_charges) ignore = bq_end()
      if (with_constraints) call cons_end(rtdb)
      nwchemc_run_task = ok
      return
      end

C     NWChem's analytic Hessian has no terms for point charges and for
C     constraint springs, and NWChem does not check for them. Differences
C     of gradients have both.
      subroutine nwchemc_choose_hessian(rtdb, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
      integer rtdb
      logical ok
      logical numerical, springs
      character*255 name

      ok = .true.
      if (rtdb_get(rtdb, 'task:numerical', mt_log, 1, numerical)) return
      numerical = rtdb_cget(rtdb, 'bq', 1, name)
      call nwchemc_constraint_springs(rtdb, springs)
      if (springs) numerical = .true.
      if (numerical) ok = rtdb_put(rtdb, 'task:numerical', mt_log, 1,
     $     numerical)
      return
      end

      subroutine nwchemc_constraint_springs(rtdb, springs)
      implicit none
      integer rtdb
      logical springs
      character*255 name
      external cons_active, cons_get_namespace
      external cons_hbonds, cons_hdihed, cons_hbondings, cons_pbondings
      logical cons_active
      logical cons_hbonds, cons_hdihed, cons_hbondings, cons_pbondings

      springs = .false.
      if (.not. cons_active(rtdb)) return
      call cons_get_namespace(name, rtdb)
      springs = cons_hbonds(name, rtdb)
      if (cons_hdihed(name, rtdb)) springs = .true.
      if (cons_hbondings(name, rtdb)) springs = .true.
      if (cons_pbondings(name, rtdb)) springs = .true.
      return
      end

C     Say why NWChem has no analytic Hessian for the calculation in the
C     database, or leave reason blank. NWChem's own task turns to
C     differences of gradients for some of these cases, ends the process
C     for others, and for the rest it returns a matrix with terms missing.
C     The energy run sets some of the keys, so ask before it and after it.
      subroutine nwchemc_no_analytic_hessian(rtdb, reason)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb
      character*(*) reason
      character*32 theory
      character*8 scftype
      character*255 name
      integer nopen, ival
      logical flag, springs
      double precision sigma
      logical hess_check
      external hess_check

      reason = ' '
      if (.not. rtdb_cget(rtdb, 'task:theory', 1, theory)) then
         reason = 'the theory is not set'
         return
      endif
      if (.not. inp_compare(.false., theory, 'scf') .and.
     $    .not. inp_compare(.false., theory, 'dft')) then
         reason = 'NWChem has none for the theory '//
     $        theory(1:inp_strlen(theory))//', only for scf and dft'
         return
      endif
      if (rtdb_get(rtdb, 'task:numerical', mt_log, 1, flag)) then
         if (flag) then
            reason = 'the input asks for a numerical Hessian'
            return
         endif
      endif
      if (rtdb_cget(rtdb, 'bq', 1, name)) then
         reason = 'NWChem has no terms for point charges in it'
         return
      endif
      call nwchemc_constraint_springs(rtdb, springs)
      if (springs) then
         reason = 'NWChem has no terms for constraint springs in it'
         return
      endif

      if (inp_compare(.false., theory, 'scf')) then
         if (.not. rtdb_get(rtdb, 'scf:nopen', mt_int, 1, nopen))
     $        nopen = 0
         if (.not. rtdb_cget(rtdb, 'scf:scftype', 1, scftype)) then
            scftype = 'RHF'
            if (nopen .gt. 0) scftype = 'ROHF'
         endif
         if (inp_compare(.false., scftype, 'ROHF')) then
            reason = 'NWChem has none for restricted open-shell '//
     $           'Hartree-Fock (ROHF); use UHF'
            return
         endif
      else
         if (rtdb_get(rtdb, 'dft:fractional_occup', mt_log, 1,
     $        flag)) then
            if (flag) reason = 'fractional'
         endif
         if (rtdb_get(rtdb, 'dft:fon', mt_log, 1, flag)) then
            if (flag) reason = 'fractional'
         endif
         if (rtdb_get(rtdb, 'dft:smear_sigma', mt_dbl, 1,
     $        sigma)) then
            if (sigma .gt. 0.0d0) reason = 'fractional'
         endif
         if (reason .ne. ' ') then
            reason = 'NWChem leaves the response of fractional '//
     $           'occupations (smearing) out of it'
            return
         endif
         if (rtdb_get(rtdb, 'dft:test_sic', mt_int, 1, ival)) then
            if (ival .ne. 0) then
               reason = 'NWChem has no terms for the '//
     $              'self-interaction correction in it'
               return
            endif
         endif
         if (rtdb_get(rtdb, 'dft:lcdft', mt_log, 1, flag)) then
            if (flag) then
               reason = 'NWChem has no terms for constrained DFT in it'
               return
            endif
         endif
         if (rtdb_get(rtdb, 'dft:lb94', mt_log, 1, flag)) then
            if (flag) reason = 'corrected'
         endif
         if (rtdb_get(rtdb, 'dft:cs00', mt_log, 1, flag)) then
            if (flag) reason = 'corrected'
         endif
         if (reason .ne. ' ') then
            reason = 'NWChem has none for an asymptotically '//
     $           'corrected potential (LB94 or CS00)'
            return
         endif
         if (rtdb_get(rtdb, 'dft:efield', mt_log, 1, flag)) then
            if (flag) then
               reason = 'NWChem has no terms for an electric field '//
     $              'in it'
               return
            endif
         endif
         if (rtdb_get(rtdb, 'dft:frozemb', mt_log, 1, flag)) then
            if (flag) then
               reason = 'NWChem has no terms for frozen density '//
     $              'embedding in it'
               return
            endif
         endif
         call nwchemc_no_xc_second_derivs(rtdb, reason)
         if (reason .ne. ' ') return
      endif

      if (.not. hess_check(rtdb)) then
         reason = 'NWChem has none for relativistic all-electron '//
     $        'methods, restricted open-shell DFT, a charge density '//
     $        'fit, MP2 terms or COSMO, and this input uses one of '//
     $        'them'
      endif
      return
      end

C     A term of the functional counts as one without second derivatives
C     until its number is in these lists. NWChem ends the process for most
C     of the others, such as optx, ft97, op and sogga. For the correlation
C     of cvpbe09 it returns a Hessian that is wrong by 0.02 Hartree/Bohr**2
C     for water. A term joins a list when its Hessian agrees with
C     differences of gradients.
      subroutine nwchemc_no_xc_second_derivs(rtdb, reason)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "util.fh"
#include "inp.fh"
#include "cdft.fh"
      integer rtdb
      character*(*) reason
      integer i, j, nx, nc, ival
      parameter (nx = 29, nc = 27)
      integer has_x(nx), has_c(nc)
      double precision eps
      parameter (eps = 1.0d-10)
      logical found, flag, polarized
      logical xc_getxcfac, xc_got2nd, xc_chktau
      external xc_getxcfac, xc_got2nd, xc_chktau
      data has_x /1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
     $     17, 19, 20, 22, 26, 27, 30, 31, 39, 46, 47, 60, 61, 75/
      data has_c /1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
     $     16, 17, 18, 19, 20, 21, 23, 26, 28, 41, 46, 75/

      reason = ' '
C     Without a functional in the input NWChem uses the local density.
      if (.not. xc_getxcfac(rtdb)) return
C     xc_chktau also reads this one, and it may be left from the
C     calculation before.
      if (.not. rtdb_get(rtdb, 'dft:xdm', mt_int, 1, lxdm)) lxdm = 0
      if (xc_chktau()) then
         reason = 'NWChem has none for meta-GGA functionals'
         return
      endif
      if (rtdb_get(rtdb, 'dft:cam_exch', mt_log, 1, flag)) then
         if (flag) then
            reason = 'NWChem has none for range-separated functionals'
            return
         endif
      endif
C     The nwxc module gets every derivative by automatic differentiation
C     and does not fill the factors below.
      if (util_module_avail('nwxc')) then
         call nwxc_getvals('nwxc_is_on', flag)
         if (flag) return
      endif
      if (rtdb_get(rtdb, 'dft:libxcon', mt_log, 1, flag)) then
         if (flag) then
            if (.not. xc_got2nd()) reason = 'NWChem has no second '//
     $           'derivatives for this Libxc functional'
            return
         endif
      endif
C     With both spins alike these terms are right. With an open shell the
C     Hessian of water or NH2 misses the differences of its gradients by
C     0.02 to 0.05 (perdew91, also in b3pw91 and acm, and ssb-d) and by
C     0.0007 to 0.005 (vwn_3) Hartree/Bohr**2.
      polarized = .false.
      if (rtdb_get(rtdb, 'dft:mult', mt_int, 1, ival))
     $     polarized = ival .ne. 1
      if (rtdb_get(rtdb, 'dft:ipol', mt_int, 1, ival))
     $     polarized = polarized .or. ival .eq. 2
      do i = 1, numfunc
         if (abs(xfac(i)) .gt. eps) then
            found = .false.
            do j = 1, nx
               if (has_x(j) .eq. i) found = .true.
            enddo
            if (.not. found) then
               call nwchemc_name_xc_term('x', i, reason)
               return
            endif
         endif
         if (abs(cfac(i)) .gt. eps) then
            found = .false.
            do j = 1, nc
               if (has_c(j) .eq. i) found = .true.
            enddo
            if (.not. found) then
               call nwchemc_name_xc_term('c', i, reason)
               return
            endif
            if (polarized .and. i .eq. 5) reason = 'PERDEW91'
            if (polarized .and. i .eq. 10) reason = 'VWN_3'
            if (polarized .and. i .eq. 46) reason = 'SSB-D'
            if (reason .ne. ' ') then
               reason = 'NWChem has wrong second derivatives for an '//
     $              'open shell with the '//
     $              reason(1:inp_strlen(reason))//' functional'
               return
            endif
         endif
      enddo
      return
      end

C     The names that NWChem has for the terms are not in the database
C     before the first energy.
      subroutine nwchemc_name_xc_term(kind, term, reason)
      implicit none
#include "inp.fh"
      character*(*) kind, reason
      integer term
      integer i, n
      parameter (n = 17)
      character*1 terms(n)
      character*8 names(n)
      character*4 key
      data terms /'x', 'x', 'c', 'c', 'c', 'c', 'x', 'x',
     $     'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x', 'c'/
      integer numbers(n)
      data numbers /16, 25, 22, 24, 36, 37, 45, 52, 53, 54, 55, 56, 70,
     $     72, 82, 87, 64/
      data names /'OPTX', 'FT97', 'OPTC', 'FT97', 'OP', 'OP', 'N12',
     $     'SOGGA', 'SOGGA11', 'SOGGA11X', 'B86b', 'PW86', 'LB94',
     $     'NCAP', 'N12-SX', 'NCAPR', 'CVPBE09'/

      do i = 1, n
         if (terms(i) .eq. kind .and. numbers(i) .eq. term) then
            reason = 'NWChem has no second derivatives for the '//
     $           names(i)(1:inp_strlen(names(i)))//' functional'
            return
         endif
      enddo
      write(key, '(i0)') term
      reason = 'NWChem has no second derivatives for the term '//
     $     kind//'fac('//key(1:inp_strlen(key))//') of the functional'
      return
      end

C     Direct embed: numeric geometry and library basis are stored through
C     NWChem RTDB-facing APIs; user stanzas still use NWChem input handlers.
      subroutine nwchem_legacy_energy_only(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      character*(*) errmsg
      logical status
      external task_energy, nwchemc_run_task
      logical task_energy, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_energy_grad(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, grad_h_bohr, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision grad_h_bohr(*)
      character*(*) errmsg
      integer n3
      logical status, warm_ok
      logical nwchemc_same_setup
      external nwchemc_same_setup
      external task_gradient, nwchemc_run_task, nwchemc_runs_dft
      logical task_gradient, nwchemc_run_task, nwchemc_runs_dft
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      errmsg = ' '
C     Warm multi-call (Socket POSDATA parity): after the first successful
C     full setup of this molecule, only update coordinates then
C     task_gradient. Re-doing basis/method/inputBlocks every force is ~5x
C     slower than a live NWChem socket server on the same ranks.
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      n3 = 3 * n_atoms
      warm_ok = nwchemc_same_setup(rtdb, n_atoms, atmnrs, cell_ang,
     $     has_cell, charge, mult)
      if (warm_ok) call nwchemc_update_geometry_coords(rtdb, n_atoms,
     $     pos_ang, errmsg, warm_ok)
      if (.not. warm_ok) then
C     Full method setup (same as energy_only), including inputBlocks.
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      endif
C     Both cold and warm paths: drive gradient with current geometry.
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)
      status = rtdb_cput(rtdb, 'task:operation', 1, 'gradient')
      if (.not. nwchemc_run_task(rtdb, task_gradient)) then
C        Recovery rung: a warm start from another geometry's movecs can
C        diverge where a cold atomic guess converges. Retry once from the
C        atomic guess before reporting failure.
         status = rtdb_cput(rtdb, 'scf:input vectors', 1, 'atomic')
         if (nwchemc_runs_dft(theory_name)) status = status .and.
     $        rtdb_cput(rtdb, 'dft:input vectors', 1, 'atomic')
         if (status) status = nwchemc_run_task(rtdb, task_gradient)
         if (.not. status) then
            call nwchemc_note_task_false(rtdb,
     $           'task_gradient failed (warm and atomic guess)', errmsg)
            return
         endif
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif
      if (.not. rtdb_get(rtdb, 'task:gradient', mt_dbl, n3,
     $        grad_h_bohr)) then
         if (.not. rtdb_get(rtdb, 'scf:gradient', mt_dbl, n3,
     $           grad_h_bohr)) then
            errmsg = 'rtdb_get gradient failed'
            return
         endif
      endif
      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_dipole(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, dipole_au, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision dipole_au(*)
      character*(*) errmsg
      integer i
      logical status
      external task_energy, nwchemc_run_task
      logical task_energy, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      do i = 1, 3
         dipole_au(i) = 0.0d0
      enddo
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif

      if (.not. rtdb_get(rtdb, 'task:dipole', mt_dbl, 3,
     $     dipole_au(1))) then
         if (.not. rtdb_get(rtdb, 'scf:dipole', mt_dbl, 3,
     $      dipole_au(1))) then
            if (.not. rtdb_get(rtdb, 'dft:dipole', mt_dbl, 3,
     $         dipole_au(1))) then
               errmsg = 'rtdb_get task/scf/dft dipole failed'
               return
            endif
         endif
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_polarizability(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, polarizability_au, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision polarizability_au(*)
      character*(*) errmsg
      integer i, ival, zero, one
      double precision dval, dzero
      logical lval, status
      character*255 vectors_in
      external task
      external task_energy, nwchemc_run_task
      logical task_energy, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      do i = 1, 12
         polarizability_au(i) = 0.0d0
      enddo
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif

      vectors_in = ' '
      if (theory_name .eq. 'dft') then
         if (.not. rtdb_cget(rtdb, 'dft:output vectors', 1,
     $        vectors_in)) then
            errmsg = 'rtdb_cget dft output vectors failed'
            return
         endif
      else
         if (.not. rtdb_cget(rtdb, 'scf:output vectors', 1,
     $        vectors_in)) then
            errmsg = 'rtdb_cget scf output vectors failed'
            return
         endif
      endif
      if (.not. rtdb_cput(rtdb, 'prop:input vectors', 1,
     $     vectors_in)) then
         errmsg = 'rtdb_cput prop input vectors failed'
         return
      endif

      zero = 0
      one = 1
      dzero = 0.0d0
      lval = .true.
      if (.not. rtdb_get(rtdb, 'prop:aoresponse', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'prop:aoresponse', mt_int, 1, zero)
      endif
      if (.not. rtdb_get(rtdb, 'prop:nocheck', mt_log, 1, lval)) then
         lval = .true.
         status = rtdb_put(rtdb, 'prop:nocheck', mt_log, 1, lval)
      endif
      if (.not. rtdb_get(rtdb, 'prop:newaoresp', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'prop:newaoresp', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:velocity', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:velocity', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:magneticpert', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:magneticpert', mt_int, 1,
     $      one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:giao', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:giao', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:orbeta', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:orbeta', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:gprime', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:gprime', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:quad', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:quad', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:analyze', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:analyze', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:damping', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:damping', mt_int, 1, one)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:gamwidth', mt_dbl, 1,
     $     dval)) then
         status = rtdb_put(rtdb, 'aoresponse:gamwidth', mt_dbl, 1,
     $      dzero)
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:nfreq', mt_int, 1,
     $     ival)) then
         status = rtdb_put(rtdb, 'aoresponse:nfreq', mt_int, 1, zero)
      endif

      status = rtdb_cput(rtdb, 'task:operation', 1, 'property')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)
      call task(rtdb)

      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif
      if (.not. rtdb_get(rtdb, 'aoresponse:alpha', mt_dbl, 12,
     $     polarizability_au(1))) then
         errmsg = 'rtdb_get aoresponse:alpha failed'
         return
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_quadrupole(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, quadrupole_au, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "bas.fh"
#include "geom.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision quadrupole_au(*)
      character*(*) errmsg
      integer i
      integer geom, basis
      double precision mtpval(10,3)
      character*255 vectors_in
      logical status
      external task_energy, nwchemc_run_task
      logical task_energy, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character
      external int_normalize
      logical int_normalize
      external hnd_mtpole2

      ok = -1
      energy_h = 0.0d0
      do i = 1, 6
         quadrupole_au(i) = 0.0d0
      enddo
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif

      vectors_in = ' '
      if (theory_name .eq. 'dft') then
         if (.not. rtdb_cget(rtdb, 'dft:output vectors', 1,
     $        vectors_in)) then
            errmsg = 'rtdb_cget dft output vectors failed'
            return
         endif
      else
         if (.not. rtdb_cget(rtdb, 'scf:output vectors', 1,
     $        vectors_in)) then
            errmsg = 'rtdb_cget scf output vectors failed'
            return
         endif
      endif
      if (.not. rtdb_cput(rtdb, 'prop:input vectors', 1,
     $     vectors_in)) then
         errmsg = 'rtdb_cput prop input vectors failed'
         return
      endif

      if (.not. geom_create(geom, 'geometry')) then
         errmsg = 'geom_create property failed'
         return
      endif
      if (.not. geom_rtdb_load(rtdb, geom, 'geometry')) then
         errmsg = 'geom_rtdb_load property failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. bas_create(basis, 'ao basis')) then
         errmsg = 'bas_create property failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. bas_rtdb_load(rtdb, geom, basis, 'ao basis')) then
         errmsg = 'bas_rtdb_load property failed'
         status = bas_destroy(basis)
         status = geom_destroy(geom)
         return
      endif
      if (.not. int_normalize(rtdb, basis)) then
         errmsg = 'int_normalize property failed'
         status = bas_destroy(basis)
         status = geom_destroy(geom)
         return
      endif

      call int_init(rtdb, 1, basis)
      do i = 1, 10
         mtpval(i,1) = 0.0d0
         mtpval(i,2) = 0.0d0
         mtpval(i,3) = 0.0d0
      enddo
      call hnd_mtpole2(rtdb, basis, geom, 2, mtpval)
      call int_terminate()
      do i = 1, 6
         quadrupole_au(i) = mtpval(i,1) + mtpval(i,2)
      enddo
      if (.not. bas_destroy(basis)) then
         errmsg = 'bas_destroy property failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_destroy(geom)) then
         errmsg = 'geom_destroy property failed'
         return
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_stress(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, stress_au, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision stress_au(*)
      character*(*) errmsg
      integer i
      logical status
      external task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      do i = 1, 9
         stress_au(i) = 0.0d0
      enddo
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'stress')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      call task(rtdb)

      if (.not. rtdb_get(rtdb, 'task:energy', mt_dbl, 1,
     $     energy_h)) then
         if (.not. rtdb_get(rtdb, 'pspw:energy', mt_dbl, 1,
     $      energy_h)) then
            if (.not. rtdb_get(rtdb, 'band:energy', mt_dbl, 1,
     $         energy_h)) then
               if (.not. rtdb_get(rtdb, 'paw:energy', mt_dbl, 1,
     $            energy_h)) then
                  status = rtdb_get(rtdb, 'ofpw:energy', mt_dbl, 1,
     $               energy_h)
               endif
            endif
         endif
      endif

      if (.not. rtdb_get(rtdb, 'pspw:stress', mt_dbl, 9,
     $     stress_au(1))) then
         if (.not. rtdb_get(rtdb, 'band:stress', mt_dbl, 9,
     $      stress_au(1))) then
            if (.not. rtdb_get(rtdb, 'paw:stress', mt_dbl, 9,
     $         stress_au(1))) then
               if (.not. rtdb_get(rtdb, 'ofpw:stress', mt_dbl, 9,
     $            stress_au(1))) then
                  do i = 1, 9
                     stress_au(i) = 0.0d0
                  enddo
                  errmsg = 'rtdb_get stress failed'
                  return
               endif
            endif
         endif
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_hessian(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     analytic_only, energy_h, hessian_h_bohr2, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer analytic_only
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision hessian_h_bohr2(*)
      character*(*) errmsg
      integer n3, i, j
      integer idxij, idxji
      logical status
      double precision hval
      character*255 filehess
      character*255 reason
      external task_energy, task_hessian, util_file_name
      logical task_energy, task_hessian
      external nwchemc_run_task
      logical nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      errmsg = ' '
      energy_h = 0.0d0
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      n3 = 3 * n_atoms
      do i = 1, n3 * n3
         hessian_h_bohr2(i) = 0.0d0
      enddo

      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (analytic_only .ne. 0) then
         call nwchemc_no_analytic_hessian(rtdb, reason)
         if (reason .ne. ' ') then
            errmsg = 'no analytic Hessian: '//reason
            return
         endif
      endif

C     Differences of gradients leave the energy of the last displaced
C     geometry behind, so the energy comes from a run of its own.
      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif
      if (analytic_only .ne. 0) then
         call nwchemc_no_analytic_hessian(rtdb, reason)
         if (reason .ne. ' ') then
            errmsg = 'no analytic Hessian: '//reason
            return
         endif
      else
         call nwchemc_choose_hessian(rtdb, status)
         if (.not. status) then
            errmsg = 'rtdb_put task:numerical failed'
            return
         endif
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'hessian')
      if (.not. nwchemc_run_task(rtdb, task_hessian)) then
         errmsg = 'task_hessian failed'
         return
      endif
      if (.not. rtdb_cget(rtdb, 'task:hessian file name', 1,
     $     filehess)) then
         call util_file_name('hess', .false., .false., filehess)
      endif

      open(unit=69, file=filehess, form='formatted', status='old',
     $     access='sequential', err=900)
      do i = 1, n3
         do j = 1, i
            read(69, *, err=910, end=920) hval
            idxij = (i - 1) * n3 + j
            idxji = (j - 1) * n3 + i
            hessian_h_bohr2(idxij) = hval
            hessian_h_bohr2(idxji) = hval
         enddo
      enddo
      close(unit=69, status='keep')
      errmsg = 'ok'
      ok = 0
      return

 900  continue
      errmsg = 'error opening hessian file'
      return
 910  continue
      close(unit=69, status='keep')
      errmsg = 'error reading hessian file'
      return
 920  continue
      close(unit=69, status='keep')
      errmsg = 'unexpected EOF reading hessian file'
      return
      end

      subroutine nwchem_legacy_frequencies(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, frequencies_cm1, intensities_au, normal_modes,
     $     read_modes, projected_frequencies_cm1,
     $     projected_intensities_au, read_projected, thermochemistry,
     $     read_thermo, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer read_modes
      integer read_projected
      integer read_thermo
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision frequencies_cm1(*)
      double precision intensities_au(*)
      double precision normal_modes(*)
      double precision projected_frequencies_cm1(*)
      double precision projected_intensities_au(*)
      double precision thermochemistry(*)
      character*(*) errmsg
      integer n3, nhess, i
      logical status, ignore
      external task_energy, task_freq, nwchemc_run_task
      logical task_energy, task_freq, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      errmsg = ' '
      energy_h = 0.0d0
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      n3 = 3 * n_atoms
      nhess = n3 * n3
      do i = 1, n3
         frequencies_cm1(i) = 0.0d0
         intensities_au(i) = 0.0d0
         if (read_projected .ne. 0) then
            projected_frequencies_cm1(i) = 0.0d0
            projected_intensities_au(i) = 0.0d0
         endif
      enddo
      if (read_modes .ne. 0) then
         do i = 1, nhess
            normal_modes(i) = 0.0d0
         enddo
      endif
      if (read_thermo .ne. 0) then
         do i = 1, 5
            thermochemistry(i) = 0.0d0
         enddo
      endif

      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      ignore = rtdb_delete(rtdb, 'vib:frequencies')
      ignore = rtdb_delete(rtdb, 'vib:intensities')
      if (read_projected .ne. 0) then
         ignore = rtdb_delete(rtdb, 'vib:projected frequencies')
         ignore = rtdb_delete(rtdb, 'vib:projected intensities')
      endif
      if (read_modes .ne. 0) then
         ignore = rtdb_delete(rtdb, 'mc_data:eigenvectors')
      endif
      if (read_thermo .ne. 0) then
         ignore = rtdb_delete(rtdb, 'vib:zpe')
         ignore = rtdb_delete(rtdb, 'vib:ethermal')
         ignore = rtdb_delete(rtdb, 'vib:hthermal')
         ignore = rtdb_delete(rtdb, 'vib:entropy')
         ignore = rtdb_delete(rtdb, 'vib:Cv')
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'energy')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

C     See nwchem_legacy_hessian for the order.
      if (.not. nwchemc_run_task(rtdb, task_energy)) then
         call nwchemc_note_task_false(rtdb,
     $        'task_energy/scf failed', errmsg)
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif
      call nwchemc_choose_hessian(rtdb, status)
      if (.not. status) then
         errmsg = 'rtdb_put task:numerical failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'freq')
      if (.not. nwchemc_run_task(rtdb, task_freq)) then
         errmsg = 'task_freq failed'
         return
      endif
      if (.not. rtdb_get(rtdb, 'vib:frequencies', mt_dbl, n3,
     $     frequencies_cm1(1))) then
         errmsg = 'rtdb_get vib:frequencies failed'
         return
      endif
      status = rtdb_get(rtdb, 'vib:intensities', mt_dbl, n3,
     $     intensities_au(1))
      if (read_projected .ne. 0) then
         status = rtdb_get(rtdb, 'vib:projected frequencies',
     $      mt_dbl, n3, projected_frequencies_cm1(1))
         status = rtdb_get(rtdb, 'vib:projected intensities',
     $      mt_dbl, n3, projected_intensities_au(1))
      endif
      if (read_modes .ne. 0) then
         if (.not. rtdb_get(rtdb, 'mc_data:eigenvectors', mt_dbl,
     $      nhess, normal_modes(1))) then
            errmsg = 'rtdb_get mc_data:eigenvectors failed'
            return
         endif
      endif
      if (read_thermo .ne. 0) then
         if (.not. rtdb_get(rtdb, 'vib:zpe', mt_dbl, 1,
     $      thermochemistry(1))) then
            errmsg = 'rtdb_get vib:zpe failed'
            return
         endif
         if (.not. rtdb_get(rtdb, 'vib:ethermal', mt_dbl, 1,
     $      thermochemistry(2))) then
            errmsg = 'rtdb_get vib:ethermal failed'
            return
         endif
         if (.not. rtdb_get(rtdb, 'vib:hthermal', mt_dbl, 1,
     $      thermochemistry(3))) then
            errmsg = 'rtdb_get vib:hthermal failed'
            return
         endif
         if (.not. rtdb_get(rtdb, 'vib:entropy', mt_dbl, 1,
     $      thermochemistry(4))) then
            errmsg = 'rtdb_get vib:entropy failed'
            return
         endif
         if (.not. rtdb_get(rtdb, 'vib:Cv', mt_dbl, 1,
     $      thermochemistry(5))) then
            errmsg = 'rtdb_get vib:Cv failed'
            return
         endif
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchem_legacy_optimize(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, basis_name, theory_name,
     $     scf_type, input_blocks, charge, mult, dft_direct,
     $     dft_smear_on, dft_smear_sigma, dft_smear_spinset,
     $     scf_has_options, scf_maxiter, scf_thresh, scf_tol2e,
     $     driver_has_options, driver_maxiter, driver_tolerance_mode,
     $     driver_gmax_tol, driver_grms_tol, driver_xmax_tol,
     $     driver_xrms_tol, psp_count, psp_elements, psp_types,
     $     psp_names, set_string_count, set_keys, set_values,
     $     typed_set_count, typed_set_keys, typed_set_types,
     $     typed_set_value_counts, typed_set_values,
     $     brillouin_has_options, brillouin_zone_name,
     $     brillouin_monkhorst_pack, brillouin_max_kpoints_print,
     $     brillouin_kvector_count, brillouin_kvectors,
     $     energy_h, optimized_pos_ang, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
#include "geom.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "errquit.fh"
#include "inp.fh"
      integer rtdb, n_atoms, charge, mult, ok
      integer has_cell
      integer psp_count
      integer set_string_count
      integer typed_set_count
      integer brillouin_has_options, brillouin_max_kpoints_print
      integer brillouin_kvector_count
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision pos_ang(*)
      double precision cell_ang(*)
      double precision brillouin_kvectors(*)
      integer atmnrs(*)
      integer psp_types(*)
      integer typed_set_types(*)
      integer typed_set_value_counts(*)
      integer brillouin_monkhorst_pack(3)
      character*64 basis_name
      character*64 theory_name
      character*64 scf_type
      character*64 brillouin_zone_name
      character*(*) input_blocks
      character*16 psp_elements(*)
      character*256 psp_names(*)
      character*128 set_keys(*)
      character*256 set_values(*)
      character*128 typed_set_keys(*)
      character*256 typed_set_values(64,*)
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      double precision energy_h
      double precision optimized_pos_ang(*)
      character*(*) errmsg
      integer i, iat, n3
      integer geom, ncent, alloc_status
      double precision, allocatable :: coords(:,:)
      double precision, allocatable :: zcharge(:)
      double precision scale
      character*16, allocatable :: tags(:)
      logical status
      external task_optimize, nwchemc_run_task
      logical task_optimize, nwchemc_run_task
      external nw_inp_from_character
      logical nw_inp_from_character

      ok = -1
      energy_h = 0.0d0
      errmsg = ' '
      if (rtdb .lt. 0 .or. n_atoms .le. 0) then
         errmsg = 'invalid rtdb or n_atoms'
         return
      endif
      n3 = 3 * n_atoms
      do i = 1, n3
         optimized_pos_ang(i) = 0.0d0
      enddo

      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, status)
      if (.not. status) return
      call nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, status)
      if (.not. status) return
      call nwchemc_store_pseudopotentials(rtdb, psp_count, psp_elements,
     $     psp_types, psp_names, errmsg, status)
      if (.not. status) return
      if (inp_strlen(input_blocks) .gt. 0) then
         if (.not. nw_inp_from_character(rtdb,
     $        input_blocks(1:inp_strlen(input_blocks)))) then
            errmsg = 'nw_inp_from_character inputBlocks failed'
            return
         endif
      endif
      call nwchemc_store_brillouin_zone(rtdb, brillouin_has_options,
     $     brillouin_zone_name, brillouin_monkhorst_pack,
     $     brillouin_max_kpoints_print, brillouin_kvector_count,
     $     brillouin_kvectors, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_string_sets(rtdb, set_string_count,
     $     set_keys, set_values, errmsg, status)
      if (.not. status) return
      call nwchemc_apply_direct_typed_sets(rtdb, typed_set_count,
     $     typed_set_keys, typed_set_types, typed_set_value_counts,
     $     typed_set_values, errmsg, status)
      if (.not. status) return

      call nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, status)
      if (.not. status) then
         errmsg = 'method RTDB setup failed'
         return
      endif
      status = rtdb_cput(rtdb, 'task:operation', 1, 'optimize')
      status = rtdb_cput(rtdb, 'task:theory', 1, theory_name)

      if (.not. nwchemc_run_task(rtdb, task_optimize)) then
         errmsg = 'task_optimize failed'
         return
      endif
      call nwchemc_fetch_task_energy(rtdb, theory_name, energy_h,
     $     status)
      if (.not. status) then
         errmsg = 'rtdb_get task/postscf energy failed'
         return
      endif

      if (.not. geom_create(geom, 'geometry')) then
         errmsg = 'geom_create optimized geometry failed'
         return
      endif
      if (.not. geom_rtdb_load(rtdb, geom, 'geometry')) then
         errmsg = 'geom_rtdb_load optimized geometry failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_set_user_units(geom, 'angstroms')) then
         errmsg = 'geom_set_user_units optimized geometry failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_get_user_scale(geom, scale)) then
         errmsg = 'geom_get_user_scale optimized geometry failed'
         status = geom_destroy(geom)
         return
      endif
      if (dabs(scale) .le. 1.0d-300) then
         errmsg = 'invalid optimized geometry scale'
         status = geom_destroy(geom)
         return
      endif
      allocate(coords(3,n_atoms), zcharge(n_atoms), tags(n_atoms),
     $     stat=alloc_status)
      if (alloc_status .ne. 0) then
         errmsg = 'optimized geometry allocation failed'
         status = geom_destroy(geom)
         return
      endif
      ncent = n_atoms
      if (.not. geom_cart_get(geom, ncent, tags, coords, zcharge)) then
         errmsg = 'geom_cart_get optimized geometry failed'
         deallocate(coords, zcharge, tags)
         status = geom_destroy(geom)
         return
      endif
      if (ncent .ne. n_atoms) then
         errmsg = 'optimized geometry atom count mismatch'
         deallocate(coords, zcharge, tags)
         status = geom_destroy(geom)
         return
      endif
      do iat = 1, n_atoms
         optimized_pos_ang(3 * (iat - 1) + 1) =
     $      coords(1,iat) / scale
         optimized_pos_ang(3 * (iat - 1) + 2) =
     $      coords(2,iat) / scale
         optimized_pos_ang(3 * (iat - 1) + 3) =
     $      coords(3,iat) / scale
      enddo
      deallocate(coords, zcharge, tags)
      if (.not. geom_destroy(geom)) then
         errmsg = 'geom_destroy optimized geometry failed'
         return
      endif

      errmsg = 'ok'
      ok = 0
      return
      end

      subroutine nwchemc_apply_direct_typed_sets(rtdb, set_count,
     $     set_keys, set_types, set_value_counts, set_values, errmsg,
     $     ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb, set_count
      integer set_types(*)
      integer set_value_counts(*)
      character*128 set_keys(*)
      character*256 set_values(64,*)
      character*(*) errmsg
      logical ok
      integer i, j, l_key, l_value, nvalues, maxsets, maxvalues
      parameter (maxsets = 256)
      parameter (maxvalues = 64)
      integer ivals(maxvalues)
      double precision dvals(maxvalues)
      logical lvals(maxvalues)
      character*256 cvals(maxvalues)

      ok = .false.
      if (set_count .lt. 0 .or. set_count .gt. maxsets) then
         errmsg = 'invalid direct typed set count'
         return
      endif
      do i = 1, set_count
         l_key = inp_strlen(set_keys(i))
         nvalues = set_value_counts(i)
         if (l_key .le. 0 .or. nvalues .le. 0 .or.
     $      nvalues .gt. maxvalues) then
            errmsg = 'invalid direct typed set entry'
            return
         endif
         do j = 1, nvalues
            l_value = inp_strlen(set_values(j,i))
            if (l_value .le. 0) then
               errmsg = 'empty direct typed set value'
               return
            endif
         enddo
         if (set_types(i) .eq. 2) then
            do j = 1, nvalues
               read(set_values(j,i), *, err=900) dvals(j)
            enddo
            call nwchemc_rtdb_put_dbl_array(rtdb, set_keys(i)(1:l_key),
     $         nvalues, dvals, ok)
            if (.not. ok) then
               errmsg = 'direct double set write failed'
               return
            endif
         else if (set_types(i) .eq. 3) then
            do j = 1, nvalues
               read(set_values(j,i), *, err=910) ivals(j)
            enddo
            call nwchemc_rtdb_put_int_array(rtdb, set_keys(i)(1:l_key),
     $         nvalues, ivals, ok)
            if (.not. ok) then
               errmsg = 'direct integer set write failed'
               return
            endif
         else if (set_types(i) .eq. 4) then
            do j = 1, nvalues
               call nwchemc_parse_logical(set_values(j,i),
     $            lvals(j), ok)
               if (.not. ok) then
                  errmsg = 'direct logical set parse failed'
                  return
               endif
            enddo
            call nwchemc_rtdb_put_log_array(rtdb, set_keys(i)(1:l_key),
     $         nvalues, lvals, ok)
            if (.not. ok) then
               errmsg = 'direct logical set write failed'
               return
            endif
         else
            do j = 1, nvalues
               cvals(j) = set_values(j,i)
            enddo
            if (.not. rtdb_cput(rtdb, set_keys(i)(1:l_key),
     $         nvalues, cvals)) then
               errmsg = 'direct string set write failed'
               return
            endif
         endif
      enddo
      ok = .true.
      return
 900  continue
      errmsg = 'direct double set parse failed'
      return
 910  continue
      errmsg = 'direct integer set parse failed'
      return
      end

      subroutine nwchemc_parse_logical(value, parsed, ok)
      implicit none
#include "inp.fh"
      character*(*) value
      logical parsed, ok

      ok = .true.
      if (inp_compare(.false., value, 'true') .or.
     $    inp_compare(.false., value, '.true.') .or.
     $    inp_compare(.false., value, 't')) then
         parsed = .true.
      else if (inp_compare(.false., value, 'false') .or.
     $    inp_compare(.false., value, '.false.') .or.
     $    inp_compare(.false., value, 'f')) then
         parsed = .false.
      else
         ok = .false.
      endif
      return
      end

      subroutine nwchemc_apply_direct_string_sets(rtdb, set_count,
     $     set_keys, set_values, errmsg, ok)
      implicit none
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb, set_count
      character*128 set_keys(*)
      character*256 set_values(*)
      character*(*) errmsg
      logical ok
      character*32 kind
      integer i, l_key, l_value, maxsets
      parameter (maxsets = 256)

      ok = .false.
      if (set_count .lt. 0 .or. set_count .gt. maxsets) then
         errmsg = 'invalid direct set string count'
         return
      endif
      do i = 1, set_count
         l_key = inp_strlen(set_keys(i))
         l_value = inp_strlen(set_values(i))
         if (l_key .le. 0 .or. l_value .le. 0) then
            errmsg = 'empty direct set string'
            return
         endif
C        The input block, the scf stanza and scfType can each name it.
         if (set_keys(i) .eq. 'scf:scftype') then
            if (rtdb_cget(rtdb, 'scf:scftype', 1, kind)) then
               if (.not. inp_compare(.false., kind, set_values(i))) then
                  errmsg = 'the parameters ask for two wavefunction '//
     $                 'types: '//kind(1:inp_strlen(kind))//' and '//
     $                 set_values(i)(1:l_value)
                  return
               endif
            endif
         endif
         if (.not. rtdb_cput(rtdb, set_keys(i)(1:l_key), 1,
     $      set_values(i)(1:l_value))) then
            errmsg = 'direct set string write failed'
            return
         endif
      enddo
      ok = .true.
      return
      end

C     Hand the functional to NWChem's own reader of an "xc" line, as it
C     stands for a name such as b3lyp or a sum such as xpbe96 cpbe96.
C     NWChem has no name for a few usual sums, and it ends the process at
C     an unknown one: check_functional in nwchemc.c refuses those before.
      subroutine nwchemc_apply_dft_xc(rtdb, functional, ok)
      implicit none
#include "inp.fh"
      integer rtdb
      character*64 functional
      logical ok
      character*64 terms
      character*1 newline
      integer i
      external nw_inp_from_character
      logical nw_inp_from_character

      terms = functional
      do i = 1, len(terms)
         if (terms(i:i) .eq. ',') terms(i:i) = ' '
      enddo
      if (inp_compare(.false., terms, 'blyp')) then
         terms = 'becke88 lyp'
      elseif (inp_compare(.false., terms, 'bp86')) then
         terms = 'becke88 perdew86'
      elseif (inp_compare(.false., terms, 'lda')) then
         terms = 'slater vwn_5'
      elseif (inp_compare(.false., terms, 'pbe')) then
         terms = 'xpbe96 cpbe96'
      endif
      newline = char(10)
      ok = nw_inp_from_character(rtdb, 'dft'//newline//'  xc '//
     $     terms(1:inp_strlen(terms))//newline//'end')
      return
      end

C     The words of scfType that name a kind of orbitals and no functional.
      logical function nwchemc_names_orbitals(word)
      implicit none
#include "inp.fh"
      character*64 word
      character*4 kinds(6)
      integer i
      data kinds /'rhf', 'uhf', 'rohf', 'rks', 'uks', 'roks'/

      nwchemc_names_orbitals = inp_strlen(word) .eq. 0
      do i = 1, 6
         if (inp_compare(.false., word, kinds(i)))
     $      nwchemc_names_orbitals = .true.
      enddo
      return
      end

C     Theories that run the DFT module, which has start vectors of its
C     own.
      logical function nwchemc_runs_dft(theory_name)
      implicit none
      character*64 theory_name

      nwchemc_runs_dft = theory_name(1:3) .eq. 'dft' .or.
     $     theory_name(1:5) .eq. 'tddft' .or.
     $     theory_name(1:5) .eq. 'sodft'
      return
      end

C     NWChem keeps the functional of its last DFT calculation in memory,
C     and its response equations take a calculation for DFT when they find
C     one there. Without this a Hartree-Fock Hessian after a DFT
C     calculation ends the process or starts from the DFT orbitals.
      subroutine nwchemc_forget_functional()
      implicit none
#include "cdft.fh"
#include "util.fh"
      integer i

      do i = 1, numfunc
         xfac(i) = 0.0d0
         cfac(i) = 0.0d0
         xfac_fde(i) = 0.0d0
         cfac_fde(i) = 0.0d0
      enddo
      lb94 = .false.
      cs00 = .false.
      libxcon = .false.
      if (util_module_avail('nwxc')) call nwxc_init()
      return
      end

C     Orbital files of the SCF that a theory runs. Files that the input
C     names stay. Otherwise the first run writes the orbital file of the
C     permanent directory, and it starts from the file that it writes
C     when an earlier run left one, else from the atoms. NWChem starts
C     every later run from the file that the run before it wrote.
      subroutine nwchemc_default_vectors(rtdb, theory_name, ok)
      implicit none
      integer rtdb
      character*64 theory_name
      logical ok, nwchemc_runs_dft
      external nwchemc_runs_dft

      call nwchemc_module_vectors(rtdb, 'scf', theory_name, ok)
      if (.not. ok) return
      if (nwchemc_runs_dft(theory_name))
     $   call nwchemc_module_vectors(rtdb, 'dft', theory_name, ok)
      return
      end

C     A run starts from its own orbital file if a run of the same electronic
C     state left one there, and else from the atoms.
      subroutine nwchemc_module_vectors(rtdb, module, theory_name, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb
      character*3 module
      character*64 theory_name
      logical ok
      character*255 movecs, start
      logical nwchemc_holds_state
      external nwchemc_holds_state
      integer i
      external util_file_name, util_file_name_resolve

      ok = .true.
      movecs = ' '
      if (.not. rtdb_cget(rtdb, module//':output vectors', 1,
     $     movecs)) then
         call util_file_name('movecs', .false., .false., movecs)
         call util_file_name_resolve(movecs, .false.)
         ok = rtdb_cput(rtdb, module//':output vectors', 1, movecs)
         if (.not. ok) return
      endif
      if (rtdb_cget(rtdb, module//':input vectors', 1, start)) return
      call util_file_name_resolve(movecs, .false.)
      i = inp_strlen(movecs)
      movecs(i+1:) = ' '
      if (.not. nwchemc_holds_state(rtdb, module, theory_name,
     $     movecs)) movecs = 'atomic'
      ok = rtdb_cput(rtdb, module//':input vectors', 1, movecs)
      return
      end

C     Whether an orbital file holds the charge, the spin and the kind of
C     orbitals of the calculation in the database. NWChem starts from any
C     orbitals of the right size, and from those of another state it can
C     converge to another solution.
      logical function nwchemc_holds_state(rtdb, module, theory_name,
     $     movecs)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb
      character*3 module
      character*64 theory_name
      character*(*) movecs
      character*32 kind
      integer geom, basis, sets, file_sets, nopen, ival
      double precision charge, nuclear, electrons, open_shells
      logical status, flag, free_spin
      logical geom_create, geom_destroy, geom_rtdb_load, geom_nuc_charge
      logical bas_create, bas_destroy, bas_rtdb_load
      external geom_create, geom_destroy, geom_rtdb_load
      external geom_nuc_charge, bas_create, bas_destroy, bas_rtdb_load

      nwchemc_holds_state = .false.
      call nwchemc_read_state(movecs, file_sets, electrons, open_shells)

      nopen = 0
      sets = 1
      free_spin = .false.
      if (module .eq. 'scf') then
         status = rtdb_get(rtdb, 'scf:nopen', mt_int, 1, nopen)
         if (rtdb_cget(rtdb, 'scf:scftype', 1, kind)) then
            if (inp_compare(.false., kind, 'uhf')) sets = 2
         endif
      else if (theory_name(1:5) .eq. 'sodft') then
         sets = 0
         free_spin = .true.
      else
         status = rtdb_get(rtdb, 'dft:nopen', mt_int, 1, nopen)
         if (nopen .gt. 0) sets = 2
         if (rtdb_get(rtdb, 'dft:ipol', mt_int, 1, ival))
     $        sets = max(sets, ival)
         if (rtdb_get(rtdb, 'dft:rodft', mt_log, 1, flag)) then
            if (flag) sets = 1
         endif
C        A smeared or fractional occupation does not keep the spin.
         if (rtdb_get(rtdb, 'dft:spinset', mt_log, 1, flag))
     $        free_spin = .not. flag
         if (rtdb_get(rtdb, 'dft:fon', mt_log, 1, flag))
     $        free_spin = free_spin .or. flag
      endif
      if (file_sets .ne. sets) return
      if (.not. free_spin .and.
     $    abs(open_shells - dble(nopen)) .gt. 0.01d0) return

      if (.not. rtdb_get(rtdb, 'charge', mt_dbl, 1, charge))
     $     charge = 0.0d0
C     The basis takes the electrons of its effective core potentials off
C     the nuclei of the geometry.
      if (.not. geom_create(geom, 'geometry')) return
      if (geom_rtdb_load(rtdb, geom, 'geometry')) then
         if (bas_create(basis, 'ao basis')) then
            if (bas_rtdb_load(rtdb, geom, basis, 'ao basis')) then
               if (geom_nuc_charge(geom, nuclear)) nwchemc_holds_state =
     $              abs(nuclear - charge - electrons) .lt. 0.01d0
            endif
            status = bas_destroy(basis)
         endif
      endif
      status = geom_destroy(geom)
      return
      end

C     The state in an orbital file that movecs_write of NWChem wrote: the
C     number of orbital sets, 1 for shared and 2 for separate orbitals of
C     the two spins, and the electrons and open shells from the
C     occupations. A spin-orbit file has no number of sets, and gives 0.
C     The answer for a missing file and for another format is -1.
      subroutine nwchemc_read_state(movecs, sets, electrons,
     $     open_shells)
      implicit none
#include "mafdecls.fh"
#include "global.fh"
      character*(*) movecs
      integer sets
      double precision electrons, open_shells
      double precision answer(3), total(2)
      double precision, allocatable :: occ(:)
      character*20 module
      integer u, ios, nbf, nmo(2), i, j

      answer(1) = -1.0d0
      answer(2) = 0.0d0
      answer(3) = 0.0d0
      if (ga_nodeid() .ne. 0) goto 20
      open(newunit=u, file=movecs, form='unformatted', status='old',
     $     action='read', iostat=ios)
      if (ios .ne. 0) goto 20
      read(u, iostat=ios)
      if (ios .eq. 0) read(u, iostat=ios) module
      do i = 1, 4
         if (ios .eq. 0) read(u, iostat=ios)
      enddo
      sets = 0
      if (ios .eq. 0 .and. module .ne. 'sodft') then
         read(u, iostat=ios) sets
         if (sets .lt. 1 .or. sets .gt. 2) ios = 1
      endif
      if (ios .eq. 0) read(u, iostat=ios) nbf
      if (ios .ne. 0) goto 10
      if (nbf .lt. 1) goto 10
      if (sets .gt. 0) read(u, iostat=ios) (nmo(i), i = 1, sets)
      if (ios .ne. 0) goto 10
      allocate(occ(nbf), stat=ios)
      if (ios .ne. 0) goto 10
      total(1) = 0.0d0
      total(2) = 0.0d0
      do i = 1, max(1, sets)
         read(u, iostat=ios) (occ(j), j = 1, nbf)
         if (ios .ne. 0) goto 10
         total(i) = sum(occ)
         if (i .lt. sets) then
            do j = 1, nmo(i) + 1
               read(u, iostat=ios)
               if (ios .ne. 0) goto 10
            enddo
         endif
      enddo
      answer(1) = dble(sets)
      answer(2) = total(1) + total(2)
      if (sets .eq. 2) then
         answer(3) = total(1) - total(2)
      else
         answer(3) = dble(count(abs(occ - 1.0d0) .lt. 0.01d0))
      endif
 10   close(u)
 20   call ga_brdcst(7301, answer, 3 * ma_sizeof(mt_dbl, 1, mt_byte), 0)
      sets = nint(answer(1))
      electrons = answer(2)
      open_shells = answer(3)
      return
      end

C     The plane wave modules read their own multiplicity. Like the mult of
C     their input, it also asks for orbitals of each spin. They compare the
C     state in the orbital file with the one of the calculation themselves,
C     and by default they change the occupations of the file to fit.
      subroutine nwchemc_plane_wave_state(rtdb, mult, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
      integer rtdb, mult
      logical ok, status, flag
      integer i, spins
      character*4 module(3)
      data module /'cgsd', 'band', 'cpsd'/

      ok = .true.
      if (.not. rtdb_get(rtdb, 'nwpw:adjust_skip', mt_log, 1, flag))
     $   ok = rtdb_put(rtdb, 'nwpw:adjust_skip', mt_log, 1, .true.)
      if (mult .le. 1) return
      spins = 2
      do i = 1, 3
         call nwchemc_rtdb_put_int(rtdb, module(i)//':mult', mult,
     $      status)
         ok = ok .and. status
         call nwchemc_rtdb_put_int(rtdb, module(i)//':ispin', spins,
     $      status)
         ok = ok .and. status
      enddo
      return
      end

      subroutine nwchemc_apply_method_state(rtdb, theory_name, scf_type,
     $     charge, mult, dft_direct, dft_smear_on, dft_smear_sigma,
     $     dft_smear_spinset, scf_has_options, scf_maxiter,
     $     scf_thresh, scf_tol2e, driver_has_options,
     $     driver_maxiter, driver_tolerance_mode, driver_gmax_tol,
     $     driver_grms_tol, driver_xmax_tol, driver_xrms_tol, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb, charge, mult
      integer dft_direct, dft_smear_on, dft_smear_spinset
      integer scf_has_options, scf_maxiter
      integer driver_has_options, driver_maxiter
      integer driver_tolerance_mode
      double precision driver_gmax_tol, driver_grms_tol
      double precision driver_xmax_tol, driver_xrms_tol
      character*64 theory_name
      character*64 scf_type
      double precision dft_smear_sigma
      double precision scf_thresh, scf_tol2e
      logical nwchemc_names_orbitals
      external nwchemc_names_orbitals
      double precision gmax_tol, grms_tol, xmax_tol, xrms_tol
      logical ok
      logical status, lval
      integer nopen, ival
      integer setup(2)
      double precision chg
      character*255 tddft_fn
      character*32 tce_model_existing
      character*64 kind
      logical nwchemc_runs_dft
      external util_file_name, nwchemc_runs_dft

      ok = .true.
C     New method/config: drop cached geometry handle.
      call nwchemc_reset_geom_hold(rtdb)
      if (.not. nwchemc_runs_dft(theory_name))
     $   call nwchemc_forget_functional()
      chg = dble(charge)
      call nwchemc_forget_convergence(rtdb, chg, mult)
      call nwchemc_rtdb_put_dbl(rtdb, 'charge', chg, status)
      ok = ok .and. status
      call nwchemc_rtdb_put_int(rtdb, 'spin mult', mult, status)
      ok = ok .and. status
      if (driver_has_options .ne. 0 .and. driver_maxiter .gt. 0) then
         call nwchemc_rtdb_put_int(rtdb, 'driver:nptopt',
     $      driver_maxiter, status)
         ok = ok .and. status
      endif
      if (driver_tolerance_mode .eq. 1) then
         gmax_tol = 0.000015d0
         grms_tol = 0.00001d0
         xmax_tol = 0.00006d0
         xrms_tol = 0.00004d0
      else if (driver_tolerance_mode .eq. 2) then
         gmax_tol = 0.0045d0
         grms_tol = 0.0030d0
         xmax_tol = 0.0180d0
         xrms_tol = 0.0120d0
      endif
      if (driver_tolerance_mode .eq. 1 .or.
     $    driver_tolerance_mode .eq. 2) then
         if (driver_gmax_tol .gt. 0.0d0) gmax_tol = driver_gmax_tol
         if (driver_grms_tol .gt. 0.0d0) grms_tol = driver_grms_tol
         if (driver_xmax_tol .gt. 0.0d0) xmax_tol = driver_xmax_tol
         if (driver_xrms_tol .gt. 0.0d0) xrms_tol = driver_xrms_tol
         call nwchemc_rtdb_put_dbl(rtdb, 'driver:gmax_tol',
     $      gmax_tol, status)
         ok = ok .and. status
         call nwchemc_rtdb_put_dbl(rtdb, 'driver:grms_tol',
     $      grms_tol, status)
         ok = ok .and. status
         call nwchemc_rtdb_put_dbl(rtdb, 'driver:xrms_tol',
     $      xrms_tol, status)
         ok = ok .and. status
         call nwchemc_rtdb_put_dbl(rtdb, 'driver:xmax_tol',
     $      xmax_tol, status)
         ok = ok .and. status
      endif
      if (driver_tolerance_mode .ne. 1 .and.
     $    driver_tolerance_mode .ne. 2) then
         if (driver_gmax_tol .gt. 0.0d0) then
            call nwchemc_rtdb_put_dbl(rtdb, 'driver:gmax_tol',
     $         driver_gmax_tol, status)
            ok = ok .and. status
         endif
         if (driver_grms_tol .gt. 0.0d0) then
            call nwchemc_rtdb_put_dbl(rtdb, 'driver:grms_tol',
     $         driver_grms_tol, status)
            ok = ok .and. status
         endif
         if (driver_xrms_tol .gt. 0.0d0) then
            call nwchemc_rtdb_put_dbl(rtdb, 'driver:xrms_tol',
     $         driver_xrms_tol, status)
            ok = ok .and. status
         endif
         if (driver_xmax_tol .gt. 0.0d0) then
            call nwchemc_rtdb_put_dbl(rtdb, 'driver:xmax_tol',
     $         driver_xmax_tol, status)
            ok = ok .and. status
         endif
      endif
      if (theory_name(1:3) .eq. 'dft' .or.
     $    theory_name(1:5) .eq. 'tddft' .or.
     $    theory_name(1:5) .eq. 'sodft') then
         if (.not. nwchemc_names_orbitals(scf_type)) then
            call nwchemc_apply_dft_xc(rtdb, scf_type, status)
            ok = ok .and. status
         endif
         call nwchemc_rtdb_put_int(rtdb, 'dft:mult', mult, status)
         ok = ok .and. status
         nopen = mult - 1
         call nwchemc_rtdb_put_int(rtdb, 'dft:nopen', nopen, status)
         ok = ok .and. status
         if (dft_direct .ne. 0) then
            lval = .true.
            status = rtdb_put(rtdb, 'dft:direct', mt_log, 1, lval)
            ok = ok .and. status
            ival = -1
            call nwchemc_rtdb_put_int(rtdb, 'int2e:filesize',
     $         ival, status)
            ok = ok .and. status
            call nwchemc_rtdb_put_int(rtdb, 'int2e:memsize',
     $         ival, status)
            ok = ok .and. status
         endif
         if (dft_smear_on .ne. 0 .and. dft_smear_sigma .gt. 0.0d0)
     $      then
            call nwchemc_rtdb_put_dbl(rtdb, 'dft:smear_sigma',
     $         dft_smear_sigma, status)
            ok = ok .and. status
            lval = dft_smear_spinset .ne. 0
            status = rtdb_put(rtdb, 'dft:spinset', mt_log, 1, lval)
            ok = ok .and. status
         endif
         if (scf_has_options .ne. 0) then
            if (scf_maxiter .gt. 0) then
               call nwchemc_rtdb_put_int(rtdb, 'dft:iterations',
     $            scf_maxiter, status)
               ok = ok .and. status
            endif
            if (scf_thresh .gt. 0.0d0) then
               call nwchemc_rtdb_put_dbl(rtdb, 'scf:thresh',
     $            scf_thresh, status)
               ok = ok .and. status
            endif
            if (scf_tol2e .gt. 0.0d0) then
               call nwchemc_rtdb_put_dbl(rtdb, 'dft:tol2e',
     $            scf_tol2e, status)
               ok = ok .and. status
            endif
         endif
c        TDDFT SP forces: persist CI vectors + util paths + grad root.
         if (theory_name(1:5) .eq. 'tddft') then
            lval = .true.
            status = rtdb_put(rtdb, 'tddft:lcivecs', mt_log, 1, lval)
            ok = ok .and. status
            call util_file_name('civecs', .false., .false.,
     $         tddft_fn)
            status = rtdb_cput(rtdb, 'tddft:civecs', 1, tddft_fn)
            ok = ok .and. status
            call util_file_name('trials', .false., .false.,
     $         tddft_fn)
            status = rtdb_cput(rtdb, 'tddft:trials', 1, tddft_fn)
            ok = ok .and. status
            call util_file_name('tdens', .false., .false.,
     $         tddft_fn)
            status = rtdb_cput(rtdb, 'tddft:transden', 1, tddft_fn)
            ok = ok .and. status
            ival = 1
            status = rtdb_put(rtdb, 'tddft_grad:isinglet_roots',
     $         mt_int, 1, ival)
            ok = ok .and. status
            ival = 0
            status = rtdb_put(rtdb, 'tddft_grad:itriplet_roots',
     $         mt_int, 1, ival)
            ok = ok .and. status
            ival = 1
            status = rtdb_put(rtdb, 'tddft_grad:iroots',
     $         mt_int, 1, ival)
            ok = ok .and. status
            status = rtdb_put(rtdb, 'tddft_grad:isroots',
     $         mt_int, 1, ival)
            ok = ok .and. status
            lval = .true.
            status = rtdb_put(rtdb, 'tddft:singlet', mt_log, 1, lval)
            ok = ok .and. status
            lval = .false.
            status = rtdb_put(rtdb, 'tddft:triplet', mt_log, 1, lval)
            ok = ok .and. status
         endif
      else
C        The SCF module reads the number of open shells and not the
C        multiplicity. A singlet is also what a caller gets who names no
C        multiplicity, so it leaves the nopen of the input in place.
         if (mult .gt. 1) then
            nopen = mult - 1
            call nwchemc_rtdb_put_int(rtdb, 'scf:nopen', nopen, status)
            ok = ok .and. status
         endif
C        The request of the input, or scfType, whose default is no request.
C        Post-SCF theories (ccsd/mp2/tce/...) need HF reference scftype too.
         if (.not. rtdb_cget(rtdb, 'scf:scftype', 1, kind)) then
            kind = scf_type
            status = rtdb_cput(rtdb, 'scf:scftype', 1, kind)
            ok = ok .and. status
         endif
         status = rtdb_cput(rtdb, 'scf:type', 1, kind)
         ok = ok .and. status
         if (theory_name(1:4) .eq. 'pspw' .or.
     $       theory_name(1:4) .eq. 'band' .or.
     $       theory_name(1:3) .eq. 'paw') then
            call nwchemc_plane_wave_state(rtdb, mult, status)
            ok = ok .and. status
         endif
c        TCE: promote/inputBlocks may set tce:model (mbpt2, lccsd, …);
c        only default to ccsd when unset so method-specific SP/MR is kept.
         if (theory_name(1:3) .eq. 'tce') then
            tce_model_existing = ' '
            if (.not. rtdb_cget(rtdb, 'tce:model', 1,
     $           tce_model_existing)) then
               status = rtdb_cput(rtdb, 'tce:model', 1, 'ccsd')
               ok = ok .and. status
            endif
            status = rtdb_cput(rtdb, 'tce:model2e', 1, 'default')
            ok = ok .and. status
            ival = -1
            call nwchemc_rtdb_put_int(rtdb, 'tce:fragment',
     $         ival, status)
            ok = ok .and. status
C           tce:reference 1 = RHF (default); 0 = DFT/RKS — must not force DFT.
            ival = 1
            call nwchemc_rtdb_put_int(rtdb, 'tce:reference',
     $         ival, status)
            ok = ok .and. status
            lval = .false.
            status = rtdb_put(rtdb, 'tce:densmat', mt_log, 1, lval)
            ok = ok .and. status
            lval = .true.
            status = rtdb_put(rtdb, 'tce:recompf', mt_log, 1, lval)
            ok = ok .and. status
            status = rtdb_cput(rtdb, 'tce:module', 1, 'tce')
            ok = ok .and. status
         endif
c        MCSCF active space comes from inputBlocks / typed sets, not defaults.
         if (scf_has_options .ne. 0) then
            if (scf_maxiter .gt. 0) then
               call nwchemc_rtdb_put_int(rtdb, 'scf:maxiter',
     $            scf_maxiter, status)
               ok = ok .and. status
            endif
            if (scf_thresh .gt. 0.0d0) then
               call nwchemc_rtdb_put_dbl(rtdb, 'scf:thresh',
     $            scf_thresh, status)
               ok = ok .and. status
            endif
            if (scf_tol2e .gt. 0.0d0) then
               call nwchemc_rtdb_put_dbl(rtdb, 'scf:tol2e',
     $            scf_tol2e, status)
               ok = ok .and. status
            endif
         endif
      endif
      call nwchemc_default_vectors(rtdb, theory_name, status)
      ok = ok .and. status
C     The last step of a full setup: see nwchemc_same_setup.
      if (ok) then
         setup(1) = charge
         setup(2) = mult
         ok = rtdb_put(rtdb, 'nwchemc:setup', mt_int, 2, setup)
      endif
      return
      end

C     True if the database is set up for this molecule, so that a call has
C     only new coordinates to store. nwchemc_store_geometry_cell begins a
C     setup and removes the record, nwchemc_apply_method_state ends it and
C     writes the record. A new configuration comes with an empty database.
      logical function nwchemc_same_setup(rtdb, n_atoms, atmnrs,
     $     cell_ang, has_cell, charge, mult)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
      integer rtdb, n_atoms, has_cell, charge, mult
      integer atmnrs(*)
      double precision cell_ang(*)
      integer setup(2), shape(2), i
      double precision cell(9)
      integer, allocatable :: numbers(:)

      nwchemc_same_setup = .false.
      if (.not. rtdb_get(rtdb, 'nwchemc:setup', mt_int, 2, setup))
     $     return
      if (setup(1) .ne. charge .or. setup(2) .ne. mult) return
      if (.not. rtdb_get(rtdb, 'nwchemc:setup shape', mt_int, 2,
     $     shape)) return
      if (shape(1) .ne. n_atoms) return
      if ((shape(2) .ne. 0) .neqv. (has_cell .ne. 0)) return
      allocate(numbers(n_atoms))
      if (.not. rtdb_get(rtdb, 'nwchemc:setup atoms', mt_int, n_atoms,
     $     numbers)) return
      do i = 1, n_atoms
         if (numbers(i) .ne. atmnrs(i)) return
      enddo
      if (has_cell .ne. 0) then
         if (.not. rtdb_get(rtdb, 'nwchemc:setup cell', mt_dbl, 9,
     $        cell)) return
         do i = 1, 9
            if (cell(i) .ne. cell_ang(i)) return
         enddo
      endif
      nwchemc_same_setup = .true.
      return
      end

C     NWChem returns the energy of the last run without a new one when
C     that run converged for the same geometry and basis. It does not
C     compare the charge and the multiplicity, because its own input always
C     clears the mark of convergence.
      subroutine nwchemc_forget_convergence(rtdb, charge, mult)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
      integer rtdb, mult
      double precision charge
      integer old_mult
      double precision old_charge
      logical status

      if (rtdb_get(rtdb, 'charge', mt_dbl, 1, old_charge) .and.
     $    rtdb_get(rtdb, 'spin mult', mt_int, 1, old_mult)) then
         if (old_charge .eq. charge .and. old_mult .eq. mult) return
      endif
      status = rtdb_delete(rtdb, 'scf:converged')
      status = rtdb_delete(rtdb, 'dft:converged')
      status = rtdb_delete(rtdb, 'sodft:converged')
      return
      end

c     Fetch total energy after task_energy. Prefer task:energy, then
c     theory-prefixed key (theory_name//':energy'), then scf/dft fallbacks.
      subroutine nwchemc_fetch_task_energy(rtdb, theory_name,
     $     energy_h, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb
      character*64 theory_name
      double precision energy_h
      logical ok
      character*80 theory_key
      integer lt

      ok = .false.
      if (rtdb_get(rtdb, 'task:energy', mt_dbl, 1, energy_h)) then
         ok = .true.
         return
      endif
      lt = inp_strlen(theory_name)
      if (lt .gt. 0) then
         theory_key = theory_name(1:lt)//':energy'
         if (rtdb_get(rtdb, theory_key, mt_dbl, 1, energy_h)) then
            ok = .true.
            return
         endif
c        Aliases: RI/direct MP2 store under mp2:energy; sodft under dft:energy.
         if (theory_name(1:5) .eq. 'rimp2' .or.
     $       theory_name(1:10) .eq. 'direct_mp2') then
            if (rtdb_get(rtdb, 'mp2:energy', mt_dbl, 1, energy_h)) then
               ok = .true.
               return
            endif
         endif
         if (theory_name(1:5) .eq. 'sodft' .or.
     $       theory_name(1:5) .eq. 'tddft') then
            if (rtdb_get(rtdb, 'dft:energy', mt_dbl, 1, energy_h)) then
               ok = .true.
               return
            endif
         endif
      endif
      if (rtdb_get(rtdb, 'scf:energy', mt_dbl, 1, energy_h)) then
         ok = .true.
         return
      endif
      if (rtdb_get(rtdb, 'dft:energy', mt_dbl, 1, energy_h)) then
         ok = .true.
         return
      endif
      return
      end

      subroutine nwchemc_store_pseudopotentials(rtdb, psp_count,
     $     psp_elements, psp_types, psp_names, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "btdb.fh"
#include "inp.fh"
      integer rtdb, psp_count
      character*16 psp_elements(*)
      integer psp_types(*)
      character*256 psp_names(*)
      character*(*) errmsg
      logical ok
      integer i, l_elem, l_name, psp_type, stored_type
      integer maxpsp
      parameter (maxpsp = 64)
      character*255 rtdb_name
      logical status, lval

      ok = .false.
      if (psp_count .lt. 0 .or. psp_count .gt. maxpsp) then
         errmsg = 'invalid pseudopotential count'
         return
      endif
      do i = 1, psp_count
         l_elem = inp_strlen(psp_elements(i))
         l_name = inp_strlen(psp_names(i))
         if (l_elem .le. 0 .or. l_name .le. 0) then
            errmsg = 'empty pseudopotential entry'
            return
         endif
         psp_type = psp_types(i)
         if (psp_type .eq. 2) then
            rtdb_name = psp_elements(i)(1:l_elem)//':paw_library'
            if (.not. btdb_cput(rtdb, rtdb_name, 1,
     $           psp_names(i)(1:l_name))) then
               errmsg = 'pseudopotential paw_library write failed'
               return
            endif
         else
            rtdb_name = psp_elements(i)(1:l_elem)//':pspw_library'
            if (.not. btdb_cput(rtdb, rtdb_name, 1,
     $           psp_names(i)(1:l_name))) then
               errmsg = 'pseudopotential pspw_library write failed'
               return
            endif
            if (psp_type .eq. 0 .or. psp_type .eq. 1) then
               stored_type = 0
            else if (psp_type .eq. 3) then
               stored_type = 2
            else if (psp_type .eq. 4) then
               stored_type = 3
            else
               errmsg = 'unknown pseudopotential library type'
               return
            endif
            rtdb_name = psp_elements(i)(1:l_elem)//':pspw_library_type'
            call nwchemc_rtdb_put_int(rtdb, rtdb_name, stored_type,
     $         status)
            if (.not. status) then
               errmsg = 'pseudopotential library type write failed'
               return
            endif
         endif
         lval = .true.
         rtdb_name = psp_elements(i)(1:l_elem)//':psp_reset'
         if (.not. rtdb_put(rtdb, rtdb_name, mt_log, 1, lval)) then
            errmsg = 'pseudopotential reset write failed'
            return
         endif
      enddo
      ok = .true.
      return
      end

      subroutine nwchemc_store_brillouin_zone(rtdb, has_options,
     $     zone_name, monkhorst_pack, max_kpoints_print,
     $     kvector_count, kvectors, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "inp.fh"
      integer rtdb, has_options, max_kpoints_print, kvector_count
      integer monkhorst_pack(3)
      double precision kvectors(*)
      character*64 zone_name
      character*(*) errmsg
      logical ok
      logical status, timereverse
      integer l, nx, ny, nz, nn(3), nks
      integer i1, i2, i3, i, j, k, nks2
      integer l_kvs, k_kvs
      character*255 rtdb_name
      double precision kx, ky, kz, xx, yy, zz
      double precision xxx, yyy, zzz, weight, norm

      ok = .false.
      if (has_options .eq. 0) then
         ok = .true.
         return
      endif
      if (max_kpoints_print .lt. 0) then
         errmsg = 'invalid Brillouin-zone print count'
         return
      endif
      if (kvector_count .lt. 0) then
         errmsg = 'invalid Brillouin-zone k-vector count'
         return
      endif
      l = inp_strlen(zone_name)
      if (l .le. 0) then
         zone_name = 'zone_default'
         l = 12
      endif
      status = rtdb_cput(rtdb, 'band:zone_name', 1,
     $   zone_name(1:l))
      if (.not. status) then
         errmsg = 'brillouin zone_name write failed'
         return
      endif
      if (max_kpoints_print .gt. 0) then
         rtdb_name = zone_name(1:l)//':number_kvectors_print'
         call nwchemc_rtdb_put_int(rtdb, rtdb_name,
     $      max_kpoints_print, status)
         if (.not. status) then
            errmsg = 'brillouin print count write failed'
            return
         endif
      endif
      if (monkhorst_pack(1) .ne. 0 .and.
     $    monkhorst_pack(2) .ne. 0 .and.
     $    monkhorst_pack(3) .ne. 0) then
         nx = monkhorst_pack(1)
         ny = monkhorst_pack(2)
         nz = monkhorst_pack(3)
         timereverse = .true.
         if (nx .lt. 0) then
            nx = -nx
            timereverse = .false.
         endif
         if (ny .lt. 0) then
            ny = -ny
            timereverse = .false.
         endif
         if (nz .lt. 0) then
            nz = -nz
            timereverse = .false.
         endif
         if (nx .le. 0 .or. ny .le. 0 .or. nz .le. 0) then
            errmsg = 'invalid monkhorst-pack grid'
            return
         endif
         nks = nx * ny * nz
         if (nks .le. 0) then
            errmsg = 'invalid monkhorst-pack k-vector count'
            return
         endif
         if (.not. ma_push_get(mt_dbl, 4 * nks, 'nwchemc_kvs',
     $      l_kvs, k_kvs)) then
            errmsg = 'monkhorst-pack allocation failed'
            return
         endif

         weight = 1.0d0 / dble(nks)
         xxx = 1.0d0 / (2.0d0 * dble(nx))
         yyy = 1.0d0 / (2.0d0 * dble(ny))
         zzz = 1.0d0 / (2.0d0 * dble(nz))
         k = 0
         do i3 = 0, nz - 1
            do i2 = 0, ny - 1
               do i1 = 0, nx - 1
                  xx = 1.0d0 + 2.0d0 * dble(i1) - dble(nx)
                  yy = 1.0d0 + 2.0d0 * dble(i2) - dble(ny)
                  zz = 1.0d0 + 2.0d0 * dble(i3) - dble(nz)
                  dbl_mb(k_kvs + 4 * k) = xx * xxx
                  dbl_mb(k_kvs + 4 * k + 1) = yy * yyy
                  dbl_mb(k_kvs + 4 * k + 2) = zz * zzz
                  dbl_mb(k_kvs + 4 * k + 3) = weight
                  k = k + 1
               enddo
            enddo
         enddo

         if (timereverse) then
            do i = 1, nks - 1
               if (dbl_mb(k_kvs + 4 * (i - 1) + 3) .gt. 0.0d0)
     $            then
                  do j = i + 1, nks
                     kx = dbl_mb(k_kvs + 4 * (i - 1)) +
     $                  dbl_mb(k_kvs + 4 * (j - 1))
                     ky = dbl_mb(k_kvs + 4 * (i - 1) + 1) +
     $                  dbl_mb(k_kvs + 4 * (j - 1) + 1)
                     kz = dbl_mb(k_kvs + 4 * (i - 1) + 2) +
     $                  dbl_mb(k_kvs + 4 * (j - 1) + 2)
                     if (dabs(kx) .lt. 1.0d-9 .and.
     $                   dabs(ky) .lt. 1.0d-9 .and.
     $                   dabs(kz) .lt. 1.0d-9) then
                        dbl_mb(k_kvs + 4 * (i - 1) + 3) =
     $                     dbl_mb(k_kvs + 4 * (i - 1) + 3) +
     $                     dbl_mb(k_kvs + 4 * (j - 1) + 3)
                        dbl_mb(k_kvs + 4 * (j - 1) + 3) = 0.0d0
                     endif
                  enddo
               endif
            enddo
            nks2 = 0
            do i = 1, nks
               if (dbl_mb(k_kvs + 4 * (i - 1) + 3) .gt. 0.0d0)
     $            nks2 = nks2 + 1
            enddo
            i = 1
            do while (i .lt. nks2)
               if (dbl_mb(k_kvs + 4 * (i - 1) + 3) .le. 0.0d0)
     $            then
                  do j = i + 1, nks
                     dbl_mb(k_kvs + 4 * (j - 2)) =
     $                  dbl_mb(k_kvs + 4 * (j - 1))
                     dbl_mb(k_kvs + 4 * (j - 2) + 1) =
     $                  dbl_mb(k_kvs + 4 * (j - 1) + 1)
                     dbl_mb(k_kvs + 4 * (j - 2) + 2) =
     $                  dbl_mb(k_kvs + 4 * (j - 1) + 2)
                     dbl_mb(k_kvs + 4 * (j - 2) + 3) =
     $                  dbl_mb(k_kvs + 4 * (j - 1) + 3)
                  enddo
               else
                  i = i + 1
               endif
            enddo
            do i = 1, nks2
               norm = dbl_mb(k_kvs + 4 * (i - 1)) +
     $            dbl_mb(k_kvs + 4 * (i - 1) + 1) +
     $            dbl_mb(k_kvs + 4 * (i - 1) + 2)
               if (norm .lt. 0.0d0) then
                  dbl_mb(k_kvs + 4 * (i - 1)) =
     $               -dbl_mb(k_kvs + 4 * (i - 1))
                  dbl_mb(k_kvs + 4 * (i - 1) + 1) =
     $               -dbl_mb(k_kvs + 4 * (i - 1) + 1)
                  dbl_mb(k_kvs + 4 * (i - 1) + 2) =
     $               -dbl_mb(k_kvs + 4 * (i - 1) + 2)
               endif
            enddo
            nks = nks2
         endif

         rtdb_name = zone_name(1:l)//':number_kvectors'
         call nwchemc_rtdb_put_int(rtdb, rtdb_name, nks, status)
         if (.not. status) then
            errmsg = 'monkhorst-pack k-vector count write failed'
            status = ma_pop_stack(l_kvs)
            return
         endif
         rtdb_name = zone_name(1:l)//':kvectors'
         call nwchemc_rtdb_put_dbl_array(rtdb, rtdb_name, 4 * nks,
     $      dbl_mb(k_kvs), status)
         if (.not. status) then
            errmsg = 'monkhorst-pack k-vector write failed'
            status = ma_pop_stack(l_kvs)
            return
         endif
         if (timereverse) then
            nn(1) = nx
            nn(2) = ny
            nn(3) = nz
         else
            nn(1) = -nx
            nn(2) = -ny
            nn(3) = -nz
         endif
         rtdb_name = zone_name(1:l)//':monkhorst-pack'
         call nwchemc_rtdb_put_int_array(rtdb, rtdb_name, 3, nn,
     $      status)
         if (.not. status) then
            errmsg = 'monkhorst-pack grid write failed'
            status = ma_pop_stack(l_kvs)
            return
         endif
         status = ma_pop_stack(l_kvs)
         if (.not. status) then
            errmsg = 'monkhorst-pack allocation release failed'
            return
         endif
      endif
      if (kvector_count .gt. 0) then
         rtdb_name = zone_name(1:l)//':number_kvectors'
         call nwchemc_rtdb_put_int(rtdb, rtdb_name, kvector_count,
     $      status)
         if (.not. status) then
            errmsg = 'brillouin k-vector count write failed'
            return
         endif
         rtdb_name = zone_name(1:l)//':kvectors'
         call nwchemc_rtdb_put_dbl_array(rtdb, rtdb_name,
     $      4 * kvector_count, kvectors, status)
         if (.not. status) then
            errmsg = 'brillouin k-vector write failed'
            return
         endif
      endif
      ok = .true.
      return
      end

      subroutine nwchemc_store_brillouin_dos_zones(rtdb, zone_count,
     $     zone_names, zone_grids, errmsg, ok)
      implicit none
#include "inp.fh"
      integer rtdb, zone_count
      integer zone_grids(3,*)
      character*64 zone_names(*)
      character*(*) errmsg
      logical ok
      integer i, l, nx, ny, nz, num_kvectors, i1, i2, i3, k, alloc_stat
      integer grid3(3)
      character*80 rtdb_name
      logical status
      double precision, allocatable :: kvs(:)
      double precision xxx, yyy, zzz, xx, yy, zz

c     Mirror NWChem dos_states_set RTDB keys without linking NWPW archives
c     (SCF-only NWChem trees lack dos_states_set). Writes:
c     <zone>:number_kvectors, <zone>:kvectors (4*N), <zone>:dos-grid.
      ok = .false.
      if (zone_count .lt. 0) then
         errmsg = 'invalid Brillouin DOS zone count'
         return
      endif
      do i = 1, zone_count
         l = inp_strlen(zone_names(i))
         if (l .le. 0) then
            errmsg = 'empty Brillouin DOS zone name'
            return
         endif
         nx = zone_grids(1,i)
         ny = zone_grids(2,i)
         nz = zone_grids(3,i)
         if (nx .le. 0 .or. ny .le. 0 .or. nz .le. 0) then
            errmsg = 'invalid Brillouin DOS grid'
            return
         endif
         num_kvectors = nx * ny * nz
         if (num_kvectors .le. 0) then
            errmsg = 'invalid Brillouin DOS k-vector count'
            return
         endif
         allocate(kvs(4 * num_kvectors), stat=alloc_stat)
         if (alloc_stat .ne. 0) then
            errmsg = 'brillouin DOS k-vector allocate failed'
            return
         endif
         xxx = 1.0d0 / dble(nx)
         yyy = 1.0d0 / dble(ny)
         zzz = 1.0d0 / dble(nz)
         k = 0
         do i3 = 0, nz - 1
            do i2 = 0, ny - 1
               do i1 = 0, nx - 1
                  xx = dble(i1)
                  yy = dble(i2)
                  zz = dble(i3)
                  kvs(4 * k + 1) = xx * xxx
                  kvs(4 * k + 2) = yy * yyy
                  kvs(4 * k + 3) = zz * zzz
                  kvs(4 * k + 4) = -1.0d0
                  k = k + 1
               enddo
            enddo
         enddo
         rtdb_name = zone_names(i)(1:l)//':number_kvectors'
         call nwchemc_rtdb_put_int(rtdb, rtdb_name, num_kvectors,
     $        status)
         if (.not. status) then
            deallocate(kvs)
            errmsg = 'brillouin DOS k-vector count write failed'
            return
         endif
         rtdb_name = zone_names(i)(1:l)//':kvectors'
         call nwchemc_rtdb_put_dbl_array(rtdb, rtdb_name,
     $        4 * num_kvectors, kvs, status)
         deallocate(kvs)
         if (.not. status) then
            errmsg = 'brillouin DOS k-vector write failed'
            return
         endif
         grid3(1) = nx
         grid3(2) = ny
         grid3(3) = nz
         rtdb_name = zone_names(i)(1:l)//':dos-grid'
         call nwchemc_rtdb_put_int_array(rtdb, rtdb_name, 3, grid3,
     $        status)
         if (.not. status) then
            errmsg = 'brillouin DOS grid write failed'
            return
         endif
      enddo
      ok = .true.
      return
      end


      subroutine nwchemc_update_geometry_coords(rtdb, n_atoms, pos_ang,
     $     errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "stdio.fh"
      integer rtdb, n_atoms
      double precision pos_ang(*)
      character*(*) errmsg
      logical ok
      integer iat, i, geom, maxat
      parameter (maxat = 64)
      double precision coords(3,maxat)
      double precision charge(maxat)
      character*16 tags(maxat)
      double precision scale
      logical status
      external geom_create, geom_destroy, geom_rtdb_load
      external geom_cart_get, geom_cart_set, geom_rtdb_store
      external geom_get_user_scale
      logical geom_create, geom_destroy, geom_rtdb_load
      logical geom_cart_get, geom_cart_set, geom_rtdb_store
      logical geom_get_user_scale

      ok = .false.
      if (n_atoms .le. 0 .or. n_atoms .gt. maxat) then
         errmsg = 'invalid geometry atom count'
         return
      endif
C     Live geometry handle in RTDB (no COMMON; GCC16 rejects COMMON+SAVE).
      if (.not. rtdb_get(rtdb, 'nwchemc:geom_hold', mt_int, 1, geom))
     $     geom = -1
      if (geom .lt. 0) then
         if (.not. geom_create(geom, 'geometry')) then
            errmsg = 'geom_create failed'
            return
         endif
         if (.not. geom_rtdb_load(rtdb, geom, 'geometry')) then
            status = geom_destroy(geom)
            errmsg = 'geom_rtdb_load failed'
            return
         endif
         status = rtdb_put(rtdb, 'nwchemc:geom_hold', mt_int, 1, geom)
      endif
      if (.not. geom_cart_get(geom, n_atoms, tags, coords, charge)) then
         errmsg = 'geom_cart_get failed'
         return
      endif
      if (.not. geom_get_user_scale(geom, scale)) then
         errmsg = 'geom_get_user_scale failed'
         return
      endif
      do iat = 1, n_atoms
         do i = 1, 3
            coords(i, iat) = pos_ang(3 * (iat - 1) + i) * scale
         enddo
      enddo
      if (.not. geom_cart_set(geom, n_atoms, tags, coords, charge)) then
         errmsg = 'geom_cart_set failed'
         return
      endif
      if (.not. geom_rtdb_store(rtdb, geom, 'geometry')) then
         errmsg = 'geom_rtdb_store failed'
         return
      endif
      errmsg = 'ok'
      ok = .true.
      return
      end


      subroutine nwchemc_reset_geom_hold(rtdb)
      implicit none
#include "rtdb.fh"
#include "mafdecls.fh"
      integer rtdb, geom
      logical status
      external geom_destroy
      logical geom_destroy
      if (rtdb .lt. 0) return
      if (.not. rtdb_get(rtdb, 'nwchemc:geom_hold', mt_int, 1, geom))
     $     return
      if (geom .ge. 0) then
         status = geom_destroy(geom)
      endif
      status = rtdb_delete(rtdb, 'nwchemc:geom_hold')
      return
      end

      subroutine nwchemc_store_geometry(rtdb, n_atoms, pos_ang,
     $     atmnrs, errmsg, ok)
      implicit none
      integer rtdb, n_atoms
      double precision pos_ang(*)
      integer atmnrs(*)
      character*(*) errmsg
      logical ok
      double precision cell_ang(9)
      integer i

      do i = 1, 9
         cell_ang(i) = 0.0d0
      enddo
      call nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, 0, errmsg, ok)
      return
      end

      subroutine nwchemc_store_geometry_cell(rtdb, n_atoms, pos_ang,
     $     atmnrs, cell_ang, has_cell, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "stdio.fh"
      integer rtdb, n_atoms
      integer has_cell
      double precision pos_ang(*)
      double precision cell_ang(*)
      integer atmnrs(*)
      character*(*) errmsg
      logical ok
      integer iat, i, j, geom, alloc_status
      integer shape(2)
      double precision, allocatable :: coords(:,:)
      double precision, allocatable :: charge(:)
      double precision, allocatable :: mass(:)
      double precision amat(3,3)
      double precision scale
      character*16, allocatable :: tags(:)
      logical status
      external geom_create, geom_destroy, geom_set_user_units
      external geom_get_user_scale, geom_cart_set, geom_masses_set
      external geom_rtdb_store, geom_atn_to_default_mass
      external geom_amatrix_set, geom_isystype_set, geom_P1_set
      logical geom_create, geom_destroy, geom_set_user_units
      logical geom_get_user_scale, geom_cart_set, geom_masses_set
      logical geom_rtdb_store, geom_atn_to_default_mass
      logical geom_amatrix_set, geom_isystype_set, geom_P1_set

      ok = .false.
      status = rtdb_delete(rtdb, 'nwchemc:setup')
      if (n_atoms .le. 0) then
         errmsg = 'invalid geometry atom count'
         return
      endif
      allocate(coords(3,n_atoms), charge(n_atoms), mass(n_atoms),
     $     tags(n_atoms), stat=alloc_status)
      if (alloc_status .ne. 0) then
         errmsg = 'geometry allocation failed'
         return
      endif
C     A new setup: NWChem leaves the spin state and the orbital file of the
C     run before in the database, and the input of this one comes later.
      status = rtdb_delete(rtdb, 'scf:nopen')
      status = rtdb_delete(rtdb, 'scf:scftype')
      status = rtdb_delete(rtdb, 'dft:scftype')
      status = rtdb_delete(rtdb, 'dft:ipol')
      status = rtdb_delete(rtdb, 'scf:input vectors')
      status = rtdb_delete(rtdb, 'dft:input vectors')
      status = rtdb_delete(rtdb, 'cgsd:mult')
      status = rtdb_delete(rtdb, 'cgsd:ispin')
      status = rtdb_delete(rtdb, 'band:mult')
      status = rtdb_delete(rtdb, 'band:ispin')
      status = rtdb_delete(rtdb, 'cpsd:mult')
      status = rtdb_delete(rtdb, 'cpsd:ispin')
      if (.not. geom_create(geom, 'geometry')) then
         errmsg = 'geom_create failed'
         deallocate(coords, charge, mass, tags)
         return
      endif
      if (.not. geom_set_user_units(geom, 'angstroms')) then
         errmsg = 'geom_set_user_units failed'
         deallocate(coords, charge, mass, tags)
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_get_user_scale(geom, scale)) then
         errmsg = 'geom_get_user_scale failed'
         deallocate(coords, charge, mass, tags)
         status = geom_destroy(geom)
         return
      endif
      if (has_cell .ne. 0) then
         do j = 1, 3
            do i = 1, 3
               amat(i,j) = cell_ang(3 * (j - 1) + i) * scale
            enddo
         enddo
         if (.not. geom_amatrix_set(geom, amat)) then
            errmsg = 'geom_amatrix_set failed'
            deallocate(coords, charge, mass, tags)
            status = geom_destroy(geom)
            return
         endif
         if (.not. geom_isystype_set(geom, 3)) then
            errmsg = 'geom_isystype_set failed'
            deallocate(coords, charge, mass, tags)
            status = geom_destroy(geom)
            return
         endif
         if (.not. geom_P1_set(geom)) then
            errmsg = 'geom_P1_set failed'
            deallocate(coords, charge, mass, tags)
            status = geom_destroy(geom)
            return
         endif
      endif
      do iat = 1, n_atoms
         call nwchemc_z_to_elem(atmnrs(iat), tags(iat))
         coords(1,iat) = pos_ang(3 * (iat - 1) + 1) * scale
         coords(2,iat) = pos_ang(3 * (iat - 1) + 2) * scale
         coords(3,iat) = pos_ang(3 * (iat - 1) + 3) * scale
         charge(iat) = dble(atmnrs(iat))
         if (.not. geom_atn_to_default_mass(atmnrs(iat), mass(iat)))
     $      mass(iat) = 0.0d0
      enddo
      if (.not. geom_cart_set(geom, n_atoms, tags, coords, charge)) then
         errmsg = 'geom_cart_set failed'
         deallocate(coords, charge, mass, tags)
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_masses_set(geom, n_atoms, mass)) then
         errmsg = 'geom_masses_set failed'
         deallocate(coords, charge, mass, tags)
         status = geom_destroy(geom)
         return
      endif
      deallocate(coords, charge, mass, tags)
      call geom_compute_values(geom)
      if (.not. geom_rtdb_store(rtdb, geom, 'geometry')) then
         errmsg = 'geom_rtdb_store failed'
         status = geom_destroy(geom)
         return
      endif
      if (.not. geom_destroy(geom)) then
         errmsg = 'geom_destroy failed'
         return
      endif
      shape(1) = n_atoms
      shape(2) = has_cell
      status = rtdb_put(rtdb, 'nwchemc:setup shape', mt_int, 2, shape)
      status = status .and. rtdb_put(rtdb, 'nwchemc:setup atoms',
     $     mt_int, n_atoms, atmnrs)
      if (has_cell .ne. 0) status = status .and.
     $     rtdb_put(rtdb, 'nwchemc:setup cell', mt_dbl, 9, cell_ang)
      if (.not. status) then
         errmsg = 'rtdb_put of the molecule failed'
         return
      endif
      ok = .true.
      return
      end

c     Embed basis options (set from Cap'n Proto NWChemBasisStanza via C ABI).
c     library_root: 0=unspecified, 1=classic libraries/, 2=libraries.bse/
c     angular_kind: 0=unspecified, 1=cartesian, 2=spherical
c     segment_mode: 0=unspecified, 1=segment, 2=nosegment
      block data nwchemc_basis_opts_bd
      integer nwchemc_basis_library_root
      integer nwchemc_basis_angular_kind
      integer nwchemc_basis_segment_mode
      integer nwchemc_basis_legacy_spherical
      character*64 nwchemc_basis_ecp_name
      integer nwchemc_basis_elem_n
      character*16 nwchemc_basis_elem_tags(64)
      character*64 nwchemc_basis_elem_libs(64)
      common /nwchemc_basis_opts/ nwchemc_basis_library_root,
     $     nwchemc_basis_angular_kind, nwchemc_basis_segment_mode,
     $     nwchemc_basis_legacy_spherical, nwchemc_basis_ecp_name,
     $     nwchemc_basis_elem_n, nwchemc_basis_elem_tags,
     $     nwchemc_basis_elem_libs
      data nwchemc_basis_library_root /0/
      data nwchemc_basis_angular_kind /0/
      data nwchemc_basis_segment_mode /0/
      data nwchemc_basis_legacy_spherical /0/
      data nwchemc_basis_ecp_name /' '/
      data nwchemc_basis_elem_n /0/
      end

      subroutine nwchemc_set_basis_options(library_root, angular_kind,
     $     segment_mode, legacy_spherical, ecp_name, ecp_len,
     $     elem_n, elem_tags, elem_libs)
      implicit none
      integer library_root, angular_kind, segment_mode, legacy_spherical
      integer ecp_len, elem_n
      character*(*) ecp_name
      character*16 elem_tags(*)
      character*64 elem_libs(*)
      integer i, ncopy
      integer nwchemc_basis_library_root
      integer nwchemc_basis_angular_kind
      integer nwchemc_basis_segment_mode
      integer nwchemc_basis_legacy_spherical
      character*64 nwchemc_basis_ecp_name
      integer nwchemc_basis_elem_n
      character*16 nwchemc_basis_elem_tags(64)
      character*64 nwchemc_basis_elem_libs(64)
      common /nwchemc_basis_opts/ nwchemc_basis_library_root,
     $     nwchemc_basis_angular_kind, nwchemc_basis_segment_mode,
     $     nwchemc_basis_legacy_spherical, nwchemc_basis_ecp_name,
     $     nwchemc_basis_elem_n, nwchemc_basis_elem_tags,
     $     nwchemc_basis_elem_libs
      save /nwchemc_basis_opts/

      nwchemc_basis_library_root = library_root
      nwchemc_basis_angular_kind = angular_kind
      nwchemc_basis_segment_mode = segment_mode
      nwchemc_basis_legacy_spherical = legacy_spherical
      nwchemc_basis_ecp_name = ' '
      if (ecp_len .gt. 0) then
         ncopy = min(ecp_len, 64)
         nwchemc_basis_ecp_name(1:ncopy) = ecp_name(1:ncopy)
      endif
      nwchemc_basis_elem_n = 0
      if (elem_n .gt. 0) then
         ncopy = min(elem_n, 64)
         nwchemc_basis_elem_n = ncopy
         do i = 1, ncopy
            nwchemc_basis_elem_tags(i) = elem_tags(i)
            nwchemc_basis_elem_libs(i) = elem_libs(i)
         enddo
      endif
      return
      end

c     Map on-disk library filename form to NWChem in-file standard name.
c     NWChem bas_tag_lib builds filenames by replacing * with s; file keys
c     keep stars (e.g. basis "H_6-31G*"). Accept either form by peeking the
c     library file for the first basis/ecp "TAG_STANDARD" matching TAG.
      subroutine nwchemc_resolve_library_standard(basis_in, tag,
     $     standard, is_ecp)
      implicit none
#include "baslibraryP.fh"
#include "inp.fh"
#include "stdio.fh"
      character*(*) basis_in
      character*16 tag
      character*(*) standard
      logical is_ecp
      character*255 filestring, field, key, want
      character*255 std_try, basis_lc
      integer i, lenn, lena, ind, ios, klen
      logical file_exists, found
      character*1 ch

      standard = basis_in
      basis_lc = basis_in
      call inp_lcase(basis_lc)
c     Build filename the same way bas_tag_lib does from the given name.
      filestring = user_library_name
      lenn = inp_strlen(filestring)
      if (lenn .gt. 0) then
#ifdef WIN32
         if (filestring(lenn:lenn) .eq. '\') then
#else
         if (filestring(lenn:lenn) .eq. '/') then
#endif
            lena = lenn
            do 31 ind = 1, inp_strlen(basis_lc)
               ch = basis_lc(ind:ind)
               if (ch .eq. '(' .or. ch .eq. ')' .or.
     $              ch .eq. '[' .or. ch .eq. ']') goto 31
               lena = lena + 1
               if (ch .eq. ',' .or. ch .eq. '/' .or. ch .eq. ' ') then
                  filestring(lena:lena) = '_'
               elseif (ch .eq. '*') then
                  filestring(lena:lena) = 's'
               else
                  filestring(lena:lena) = ch
               endif
 31         continue
            call inp_lcase(filestring(lenn+1:))
         else
            filestring = basis_lc
         endif
      else
         filestring = basis_lc
      endif
      inquire(file=filestring, exist=file_exists)
      if (.not. file_exists) return
c     Prefer standard already containing * (star form) when given.
      do i = 1, inp_strlen(basis_lc)
         if (basis_lc(i:i) .eq. '*') return
      enddo
c     Peek file for basis "tag_standard" entries (same search key layout).
      open(unit=98, file=filestring, status='old', iostat=ios)
      if (ios .ne. 0) return
      want = tag
      call inp_lcase(want)
      lenn = inp_strlen(want)
      want(lenn+1:lenn+1) = '_'
      found = .false.
 40   read(98, '(a)', end=50, err=50) field
      call inp_lcase(field)
      if (is_ecp) then
         if (field(1:3) .ne. 'ecp') goto 40
      else
         if (field(1:5) .ne. 'basis') goto 40
      endif
c     Find quoted key after basis/ecp
      i = index(field, '"')
      if (i .le. 0) goto 40
      key = field(i+1:)
      i = index(key, '"')
      if (i .le. 0) goto 40
      key = key(1:i-1)
      call inp_lcase(key)
      klen = inp_strlen(want)
      if (key(1:klen) .ne. want(1:klen)) goto 40
c     Remainder after tag_ is the standard name (underscores -> spaces later
c     handled by bas_tag_lib).
      std_try = key(klen+1:)
      if (inp_strlen(std_try) .gt. 0) then
         standard = std_try
         found = .true.
      endif
      if (found) goto 50
      goto 40
 50   close(98)
c     Heuristic fallback if peek failed: trailing gss -> g**, gs -> g*
      if (.not. found .and. .not. is_ecp) then
         lenn = inp_strlen(basis_lc)
         if (lenn .ge. 3 .and. basis_lc(lenn-2:lenn) .eq. 'gss') then
            standard = basis_lc(1:lenn-2)//'**'
         elseif (lenn .ge. 2 .and. basis_lc(lenn-1:lenn) .eq. 'gs') then
            standard = basis_lc(1:lenn-1)//'*'
         endif
      endif
      return
      end

      subroutine nwchemc_store_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, errmsg, ok)
      implicit none
      integer rtdb, n_atoms
      integer atmnrs(*)
      character*(*) basis_name
      character*(*) errmsg
      logical ok
      logical status
      character*64 ecp_name
      integer nwchemc_basis_library_root
      integer nwchemc_basis_angular_kind
      integer nwchemc_basis_segment_mode
      integer nwchemc_basis_legacy_spherical
      character*64 nwchemc_basis_ecp_name
      integer nwchemc_basis_elem_n
      character*16 nwchemc_basis_elem_tags(64)
      character*64 nwchemc_basis_elem_libs(64)
      common /nwchemc_basis_opts/ nwchemc_basis_library_root,
     $     nwchemc_basis_angular_kind, nwchemc_basis_segment_mode,
     $     nwchemc_basis_legacy_spherical, nwchemc_basis_ecp_name,
     $     nwchemc_basis_elem_n, nwchemc_basis_elem_tags,
     $     nwchemc_basis_elem_libs
      save /nwchemc_basis_opts/

      ok = .false.
      if (n_atoms .le. 0) then
         errmsg = 'invalid basis atom count'
         return
      endif
c     AO basis plus RI-MP2 fitting basis (same library atoms) for rimp2.
      call nwchemc_store_one_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, 'ao basis', .false., errmsg, status)
      if (.not. status) return
      call nwchemc_store_one_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, 'ri-mp2 basis', .false., errmsg, status)
      if (.not. status) return
      ecp_name = nwchemc_basis_ecp_name
      if (ecp_name .ne. ' ') then
         call nwchemc_store_one_library_basis(rtdb, n_atoms, atmnrs,
     $        ecp_name, 'ecp basis', .true., errmsg, status)
         if (.not. status) return
      endif
      ok = .true.
      errmsg = 'ok'
      return
      end

      subroutine nwchemc_store_one_library_basis(rtdb, n_atoms, atmnrs,
     $     basis_name, rtdb_key, is_ecp, errmsg, ok)
      implicit none
#include "mafdecls.fh"
#include "rtdb.fh"
#include "stdio.fh"
#include "baslibraryP.fh"
#include "inp.fh"
      integer rtdb, n_atoms
      integer atmnrs(*)
      character*(*) basis_name
      character*(*) rtdb_key
      logical is_ecp
      character*(*) errmsg
      logical ok
      integer iat, j, nlib, ntags, basis, alloc_status, ie
      character*16, allocatable :: tags(:)
      character*16 tag
      character*255 mydir
      character*255 standard
      character*256 filename
      character*64 lib_for_tag
      logical seen
      logical status
      logical osegment, oshell_is_rel, read_sphere, want_sph
      integer nwchemc_basis_library_root
      integer nwchemc_basis_angular_kind
      integer nwchemc_basis_segment_mode
      integer nwchemc_basis_legacy_spherical
      character*64 nwchemc_basis_ecp_name
      integer nwchemc_basis_elem_n
      character*16 nwchemc_basis_elem_tags(64)
      character*64 nwchemc_basis_elem_libs(64)
      common /nwchemc_basis_opts/ nwchemc_basis_library_root,
     $     nwchemc_basis_angular_kind, nwchemc_basis_segment_mode,
     $     nwchemc_basis_legacy_spherical, nwchemc_basis_ecp_name,
     $     nwchemc_basis_elem_n, nwchemc_basis_elem_tags,
     $     nwchemc_basis_elem_libs
      save /nwchemc_basis_opts/
      external bas_create, bas_tag_lib, bas_rtdb_store
      external bas_do_destroy, bas_set_library_name
      external bas_add_ucnt_init, bas_add_ucnt_tidy
      external bas_set_spherical, bas_set_ecp_basis, bas_set_ecp_name
      logical bas_create, bas_rtdb_store, bas_do_destroy
      logical bas_add_ucnt_init, bas_add_ucnt_tidy
      logical bas_set_spherical, bas_set_ecp_basis, bas_set_ecp_name

      ok = .false.
      allocate(tags(n_atoms), stat=alloc_status)
      if (alloc_status .ne. 0) then
         errmsg = 'basis tag allocation failed'
         return
      endif
      mydir = ' '
c     classic/unspecified: empty mydir => NWCHEM_BASIS_LIBRARY / nwchemrc /
c     compiled basis/libraries/. bse => bas_set_library_name('libraries.bse').
      if (nwchemc_basis_library_root .eq. 2) mydir = 'libraries.bse'
      call bas_set_library_name(mydir)
      if (.not. bas_create(basis, rtdb_key)) then
         errmsg = 'bas_create failed'
         deallocate(tags)
         return
      endif
c     Mark ECP handles so bas_tag_lib searches ecp keys (not basis keys).
      if (is_ecp) then
         if (.not. bas_set_ecp_basis(basis)) then
            errmsg = 'bas_set_ecp_basis failed'
            deallocate(tags)
            status = bas_do_destroy(basis)
            return
         endif
      endif
      if (.not. bas_add_ucnt_init(basis)) then
         errmsg = 'bas_add_ucnt_init failed'
         deallocate(tags)
         status = bas_do_destroy(basis)
         return
      endif
      want_sph = .false.
      if (nwchemc_basis_angular_kind .eq. 2) then
         want_sph = .true.
      elseif (nwchemc_basis_angular_kind .eq. 1) then
         want_sph = .false.
      elseif (nwchemc_basis_legacy_spherical .ne. 0) then
         want_sph = .true.
      endif
c     Default cartesian until library shells are loaded; apply angularKind
c     after bas_tag_lib so classic library parsers are unchanged.
      if (.not. bas_set_spherical(basis, .false.)) then
         errmsg = 'bas_set_spherical failed'
         deallocate(tags)
         status = bas_do_destroy(basis)
         return
      endif
c     Associate AO basis with RTDB ECP name so bas_rtdb_load links them.
      if (.not. is_ecp .and. nwchemc_basis_ecp_name .ne. ' ') then
         if (.not. bas_set_ecp_name(basis, 'ecp basis')) then
            errmsg = 'bas_set_ecp_name failed'
            deallocate(tags)
            status = bas_do_destroy(basis)
            return
         endif
      endif
      ntags = 0
      osegment = .true.
      if (nwchemc_basis_segment_mode .eq. 2) osegment = .false.
      if (nwchemc_basis_segment_mode .eq. 1) osegment = .true.
      oshell_is_rel = .false.
      read_sphere = .false.
      nlib = inp_strlen(user_library_name)
      if (nlib .ge. 15) then
         if (user_library_name(nlib - 14:nlib) .eq.
     $      '/libraries.bse/') read_sphere = .true.
      endif
c     Do not force read_sphere for classic libraries/; those files often
c     include a SPHERICAL token that bas_tag_lib only consumes when
c     read_sphere is set for BSE. Angular kind uses bas_set_spherical after.
      do iat = 1, n_atoms
         call nwchemc_z_to_elem(atmnrs(iat), tag)
         seen = .false.
         do j = 1, ntags
            if (tags(j) .eq. tag) seen = .true.
         enddo
         if (.not. seen) then
            ntags = ntags + 1
            tags(ntags) = tag
            lib_for_tag = basis_name
            do ie = 1, nwchemc_basis_elem_n
               if (inp_compare(.false., nwchemc_basis_elem_tags(ie),
     $              tag)) then
                  lib_for_tag = nwchemc_basis_elem_libs(ie)
               endif
            enddo
            call nwchemc_resolve_library_standard(lib_for_tag, tag,
     $           standard, is_ecp)
            filename = user_library_name
            call bas_tag_lib(basis, osegment, tag, tag, standard,
     $           filename, oshell_is_rel, read_sphere)
         endif
      enddo
      if (want_sph .and. .not. is_ecp) then
         if (.not. bas_set_spherical(basis, .true.)) then
            errmsg = 'bas_set_spherical failed'
            deallocate(tags)
            status = bas_do_destroy(basis)
            return
         endif
      endif
      deallocate(tags)
      if (.not. bas_rtdb_store(rtdb, rtdb_key, basis)) then
         errmsg = 'bas_rtdb_store failed'
         status = bas_do_destroy(basis)
         return
      endif
      if (.not. bas_add_ucnt_tidy(basis)) then
         errmsg = 'bas_add_ucnt_tidy failed'
         status = bas_do_destroy(basis)
         return
      endif
      if (.not. bas_do_destroy(basis)) then
         errmsg = 'bas_do_destroy failed'
         return
      endif
      ok = .true.
      return
      end

      subroutine nwchemc_z_to_elem(z, elem)
      implicit none
      integer z
      character*16 elem
      character*2 sym(0:118)
      data sym /'X ','H ','He','Li','Be','B ','C ','N ','O ','F ',
     $     'Ne','Na','Mg','Al','Si','P ','S ','Cl','Ar','K ','Ca',
     $     'Sc','Ti','V ','Cr','Mn','Fe','Co','Ni','Cu','Zn','Ga',
     $     'Ge','As','Se','Br','Kr','Rb','Sr','Y ','Zr','Nb','Mo',
     $     'Tc','Ru','Rh','Pd','Ag','Cd','In','Sn','Sb','Te','I ',
     $     'Xe','Cs','Ba','La','Ce','Pr','Nd','Pm','Sm','Eu','Gd',
     $     'Tb','Dy','Ho','Er','Tm','Yb','Lu','Hf','Ta','W ','Re',
     $     'Os','Ir','Pt','Au','Hg','Tl','Pb','Bi','Po','At','Rn',
     $     'Fr','Ra','Ac','Th','Pa','U ','Np','Pu','Am','Cm','Bk',
     $     'Cf','Es','Fm','Md','No','Lr','Rf','Db','Sg','Bh','Hs',
     $     'Mt','Ds','Rg','Cn','Nh','Fl','Mc','Lv','Ts','Og'/
C     Left-align element symbol in character*16 (matches geom_input tags).
      elem = ' '
      if (z .ge. 0 .and. z .le. 118) then
         elem(1:2) = sym(z)
      else
         elem(1:2) = 'X '
      endif
      return
      end

C     Open MPI Fortran bindings use default INTEGER (not necessarily
C     -fdefault-integer-8); force integer*4 for mpi_initialized args.
      subroutine nwchemc_mpi_start_if_needed(owns_mpi)
      implicit none
      integer*4 ierr4, flag4
      integer owns_mpi
      integer tcgready
      external mpi_initialized, pbeginf, tcgready
      owns_mpi = 0
      if (tcgready() .ne. 0) return
      flag4 = 0
      ierr4 = 0
      call mpi_initialized(flag4, ierr4)
      if (flag4 .eq. 0) owns_mpi = 1
      call pbeginf()
      return
      end

C     Override NWChem ga_create_JKblocked — keep stock algorithm (row_dist =
C     n1*n2) so behavior matches CLI; classic CCSD(T) fix is MA alignment
C     and ga_initialize_ltd in embed init (see nwchem_legacy_init).
      integer function ga_create_JKblocked(noper, n1, n2, label)
      implicit none
#include "errquit.fh"
#include "global.fh"
#include "mafdecls.fh"
      integer noper, n1, n2
      character*(*) label
      integer g_a
      integer row_dist, col_dist
      col_dist = 1
      row_dist = n1 * n2
      if (.not. ga_create(MT_DBL, (n1 * n2), noper, label, row_dist,
     $     col_dist, g_a)) then
         write(6, *) ' ga_create_JKblocked: ', label
         call util_flush(6)
         call errquit('ga_create_JKblocked: cannot allocate', 0, GA_ERR)
      endif
      ga_create_JKblocked = g_a
      return
      end
