picoruby-spms1
==============

[English](README.md)

SPMS-1 (type-2) を [PicoRuby](https://github.com/picoruby/picoruby) の gem にしたもの(試作)です。Raspberry Pi Pico 2 の
core 1 でシンセが動き、R2P2(PicoRuby または FemtoRuby)の Ruby スクリプトが core 0 から MIDI で鳴らします。

    require 'spms1'
    synth = SPMS1.new
    synth.note_on(60)

- 実機ではまだ動かしていません(エミュレータのみ)
- PicoRuby 本体や gem の一覧には入っていません。このフォルダから PicoRuby 4.1.0 のソースに追加します


## ビルド

R2P2 のビルドに必要なもの(R2P2 の README を参照)と、GCC 15 (arm-none-eabi) を使います。古い GCC では、コードが遅くて
シンセが間に合わないことがあります。PicoRuby 4.1.0 のソースのフォルダで:

    ruby .../spms1_type2/picoruby-spms1/install.rb .
    rake r2p2:femtoruby:pico2:prod

- PicoRuby は `r2p2:picoruby:pico2:prod`、Pico 2 W は `pico2_w`
- I2S でなく PWM オーディオにするには、`rake` の前に `SPMS1_PWM_AUDIO=1`
- "install.rb" は、各 "build_config/r2p2-*-pico2*.rb" に 1 行、R2P2 の "CMakeLists.txt" の終わりに 1 行を足します。`--remove` で
  取り除きます。コピーはしないので、このフォルダは動かさないでください
- "example/app.rb" を R2P2 のドライブに "/home/app.rb" として保存すると、起動時に動きます。デフォルトパッチを MIDI で送り、
  フレーズを鳴らします。表を書き換えると音が変わります


## クラス SPMS1

- `SPMS1.new(data_pin: 9, bclk_pin: 10, mute_off_pin: 22, pwm_l_pin: 28, pwm_r_pin: 27)` でシンセを始めます。シンセは 1 つで、
  もう一度 `new` しても同じものです
- `note_on(note, velocity)`、`note_off(note)`、`control_change(number, value)`、`program_change(program)`、`pitch_bend(value)`、
  `nrpn(msb, lsb, value)`: チャンネル 1 に送ります。空きがない間は待ちます
- `write(str)` は MIDI のバイト列を受け取り、受け取った数を返します。ほかに `putc(ch)`、`writable`、`flush` (UART に合わせたもので、何もしません)
- `status` は Hash で、`:max_us` は前回の呼び出しからの、バッファ 1 つを作る最長の時間(`:budget_us` 未満であること)、
  `:underruns` は音切れの回数です


## 注意

- フラッシュの終わりは R2P2 のファイルシステムなので、Save は何もしません。パッチは、サンプルのようにスクリプトに書いておきます
- R2P2 がファイルを書いている間も音は続き、MIDI は待ちます
- シンセは RAM を約 120 KB、フラッシュを約 270 KB 使います。PicoRuby ではスクリプト用の RAM が少なくなり、大きなスクリプトは
  入らないことがあります。FemtoRuby のほうが余裕があります。PC でコンパイルしたスクリプトなら少なく済みます。サンプルなら、
  PicoRuby のソースのフォルダで `build/r2p2-picoruby-pico2/bin/mrbc -o app.mrb app.rb` とし、"/home/app.rb" の代わりに
  "/home/app.mrb" として置きます
- picoruby-psg も core 1 を使うため、同時には使えません
