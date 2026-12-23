rem --------------------------------------------------------------------
rem Make the directory \ME on current drive & create a few subdirectories
rem --------------------------------------------------------------------
pause Put the ME distribution disk in drive A
cd \
md me
cd \me
rem --------------------------------------------------------------------
rem                  Process MEHELP - the help files
rem  We will install the help files into the \ME\HELP subdirectory.
rem --------------------------------------------------------------------
:a1
pause
md help
cd help
copy a:help /v
cd ..
rem --------------------------------------------------------------------
rem                     Process the Macro files
rem We will put the macro source files into \ME\MACROS. Compile the
rem macros which you will use by using the command "maccomp <macroname>".
rem ME does not require any macros to run, so you need not compile
rem any macros if you aren't going to be using any. We will also put
rem the alternate help files which are used by the helpme macro into
rem the \ME\MACROS\HELP subdirectory.
rem --------------------------------------------------------------------
:a2
pause We are going to install the macro files
md macros
cd macros
copy a:\macros\macros.arc /v
copy a:arce.com /v
arce macros
del macros.arc
del arce.com
md help
copy a:macros\help help /v
cd ..
rem --------------------------------------------------------------------
rem                     Process the main files
rem --------------------------------------------------------------------
:a3
copy a:*.* /v
del arce.com
cls
rem ======= ME is now installed in subdirectory \ME =========
rem To set the ME environment variable, put the line SET ME=\ME in your
rem AUTOEXEC.BAT file.
