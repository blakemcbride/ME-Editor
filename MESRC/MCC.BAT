cl /c /DDOS /DPALMER /DVM /Ox /Oi /DMSC /AL /Zie /J  %1.c > errs
if errorlevel 1 goto err
copy %1.obj o
del %1.obj
goto good
:err
me errs %1.c
:good
