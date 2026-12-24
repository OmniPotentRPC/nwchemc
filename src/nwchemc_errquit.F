C     Replacement for NWChem errquit. The engine archive is linked first,
C     and the link keeps this definition. It prints the same record NWChem
C     prints, then returns to the active shim frame.
C     With no frame active it calls ga_error, which is what NWChem does.
C     ga_error from Global Arrays itself, and signals, do not come here.
      subroutine errquit(string, icode, errcode)
      implicit none
#include "errquit.fh"
#include "global.fh"
#include "util.fh"
#include "mafdecls.fh"
#include "stdio.fh"
#include "inp.fh"
      character*(*) string
      character*255 man_sec
      character*32 cname
      character*480 text
      integer icode
      integer errcode
      integer ntext, nname
      integer*4 nwchemc_guard_enter, nwchemc_guard_armed
      integer*4 nwchemc_guard_cleaning
      external nwchemc_guard_enter, nwchemc_guard_armed
      external nwchemc_guard_cleaning
      external nwchemc_guard_store, nwchemc_guard_jump
      external nwchemc_guard_leave, nwchemc_guard_note_hit
      external ecce_print_module_entry, ecce_print1_char
      external ecce_print1, ecce_print_module_exit
      external inp_errout, inp_outrec, util_flush, ga_error

C     A second errquit while cleanup is releasing the failed calculation
C     must not abort and must not jump again. The first message stands.
      if (nwchemc_guard_cleaning() .ne. 0) then
         call nwchemc_guard_note_hit
         return
      endif
      if (nwchemc_guard_enter() .ne. 0) then
         call ga_error(string, icode)
      endif

      call ecce_print_module_entry('errquit')
      call ecce_print1_char('errquit message', string, 1)
      call ecce_print1('errquit code', mt_int, icode, 1)
      call ecce_print_module_exit('errquit', 'failed')

      man_sec = ' '
      if (ga_nodeid() .eq. 0) write(LuOut, 1)
    1 format(1x, 72('-'))
      write(LuOut, 2) string, icode
    2 format(1x, a, i20)
    3 format(/)
      write(LuOut, 1)
      call inp_errout
      write(LuOut, 1)
      write(LuOut, *) ' current input line : '
      call inp_outrec
      write(LuOut, 1)
      write(LuOut, 1)
      if (errcode .eq. UNKNOWN_ERR) then
         write(LuOut, *) 'This error has not yet been assigned to a ',
     &        'category'
         man_sec = 'No section for this category'
      endif
      if (errcode .eq. RTDB_ERR) then
         write(LuOut, *) 'An error occurred in the Runtime Database'
      endif
      if (errcode .eq. BASIS_ERR) then
         write(LuOut, *) 'There is an error in the specified basis set'
      endif
      if (errcode .eq. GEOM_ERR) then
         write(LuOut, *) 'There is an error related to the specified ',
     &        'geometry'
      endif
      if (errcode .eq. INPUT_ERR) then
         write(LuOut, *) 'There is an error in the input file'
      endif
      if (errcode .eq. CAPMIS_ERR) then
         write(LuOut, *) 'A feature requested has not yet been ',
     &        'implemented'
         write(LuOut, *)
      endif
      if (errcode .eq. INT_ERR) then
         write(LuOut, *) 'An error occurred while computing integrals'
      endif
      if (errcode .eq. DISK_ERR) then
         write(LuOut, *) 'An error occurred while trying to read or ',
     &        'write to disk space'
      endif
      if (errcode .eq. CALC_ERR) then
         write(LuOut, *) 'This type of error is most commonly ',
     &        'associated with calculations not reaching ',
     &        'convergence criteria'
      endif
      write(LuOut, 1)
      write(LuOut, *) 'For more information see the NWChem manual at ',
     &     'https://nwchemgit.github.io'
      write(LuOut, 3)
      write(LuOut, *) 'For further details see manual section: ',
     &     man_sec
      call util_flush(LuOut)

      if (nwchemc_guard_armed() .ne. 0) then
         cname = 'UNKNOWN_ERR'
         if (errcode .eq. MEM_ERR) cname = 'MEM_ERR'
         if (errcode .eq. STACK_ERR) cname = 'STACK_ERR'
         if (errcode .eq. HEAP_ERR) cname = 'HEAP_ERR'
         if (errcode .eq. RTDB_ERR) cname = 'RTDB_ERR'
         if (errcode .eq. INPUT_ERR) cname = 'INPUT_ERR'
         if (errcode .eq. CAPMIS_ERR) cname = 'CAPMIS_ERR'
         if (errcode .eq. BASIS_ERR) cname = 'BASIS_ERR'
         if (errcode .eq. GEOM_ERR) cname = 'GEOM_ERR'
         if (errcode .eq. GA_ERR) cname = 'GA_ERR'
         if (errcode .eq. MA_ERR) cname = 'MA_ERR'
         if (errcode .eq. INT_ERR) cname = 'INT_ERR'
         if (errcode .eq. DISK_ERR) cname = 'DISK_ERR'
         if (errcode .eq. CALC_ERR) cname = 'CALC_ERR'
         if (errcode .eq. FMM_ERR) cname = 'FMM_ERR'
         ntext = inp_strlen(string)
         if (ntext .gt. 420) ntext = 420
         if (ntext .lt. 1) ntext = 1
         nname = inp_strlen(cname)
         if (nname .lt. 1) nname = 1
         if (nname .gt. 32) nname = 32
         write(text, 4) string(1:ntext), icode, cname(1:nname)
    4    format(a, ' (', i12, ', ', a, ')')
         call nwchemc_guard_store(text)
         call nwchemc_guard_leave
         call nwchemc_guard_jump
      endif

      call ga_error(string, icode)
      end
