# GRUNDY NEWBRAIN

Old procedure:

* Save files with messui-217
* sox -v 0.7 SHADOW_demo.wav -1 SHADOW_demo_8b_44KHz.voc
* direct /t 476 SHADOW_demo_8b_44KHz.voc SHADOW_demo_8b_7350.TZX

New procedure:

* Split de wav in block files using sox
* Convert every file to tzx id15
* Concat tzx files in a unique tzx file
* Convert the unique file to id14 or id11 as desired
* Advantage: you can rewind between blocks using block mode

