: soX ELITE.wav -b 8 -r 11025 ELITE_8b.wav
: soX ELITE_8b.wav ELITE_8b_.wav silence 1 0.1 1%% 1 1.0 1%% : newfile : restart
: for %%i in (*.wav) do soX %%~ni.wav %%~ni_.wav silence 1 0.1 1%% 1 1.0 1%% : newfile : restart
soX %~n1.wav %~n1_.wav silence 1 0.1 1%% 1 1.0 1%% : newfile : restart
for %%i in (%~n1_*.wav) do directw %%~ni.wav
for %%i in (%~n1_*.tzx) do if %%~zi equ 19 del %%~ni.*
for %%i in (%~n1_*.tzx) do set last= %%~ni.tzx && tzxpause 5000 %%~ni.tzx
tzxpause 2000 %~n1_001.tzx
tzxpause 0 %last%
: for %%i in (%~n1_???.tzx) do del %%~ni.tzx
: for %%i in (%~n1_???_fix.tzx) do ren %%~ni.tzx %~n1_???.tzx
for %%i in (%~n1_???.tzx) do del %%~ni.tzx && ren %%~ni_fix.tzx %%~ni.tzx
concat_ %~n1_.tzx 10
minizip %~n1.zip %~n1_*.wav
: for %%i in (%~n1_*.tzx) do del %%~ni.*
del %~n1_*.*
PAUSE

