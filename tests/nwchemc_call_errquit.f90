! Calls errquit with the guard disarmed. The process must abort.
subroutine nwchemc_call_errquit() bind(C, name="nwchemc_call_errquit")
  implicit none
  interface
    subroutine errquit(string, icode, errcode)
      character(len=*), intent(in) :: string
      integer, intent(in) :: icode, errcode
    end subroutine errquit
  end interface
  call errquit("outside the shim entry points", 7, 0)
end subroutine nwchemc_call_errquit
