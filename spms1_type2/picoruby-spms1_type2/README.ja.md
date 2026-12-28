picoruby-spms1_type2
====================

[English](README.md)

SPMS-1 (type-2) を [PicoRuby](https://github.com/picoruby/picoruby) の gem にしたもの(試作)です。Raspberry Pi Pico 2 の
core 1 でシンセが動き、R2P2(PicoRuby または FemtoRuby)の Ruby スクリプトが core 0 から MIDI で鳴らします。

    require 'spms1_type2'
    synth = SPMS1.new
    synth.note_on(60)

- FemtoRuby は実機 (Pico 2) で、I2S と PWM オーディオ、UART MIDI IN を確認しています。PicoRuby は、PC でコンパイルした
  サンプル (app.mrb) で、PWM オーディオと UART MIDI IN を確認しています
- FemtoRuby をおすすめします。PicoRuby はメモリの残りが少ないので、スクリプトは PC でコンパイルしてください。それでも、
  PRMC-1 (type-9) のようなものは入らない見込みです (「注意」を参照)
- R2P2 なしの mruby と mruby/c でも、Pico SDK で作る自分のプログラムから使えます (「mruby と mruby/c」を参照)
- PicoRuby 本体や gem の一覧には入っていません。このフォルダから PicoRuby 4.1.0 のソースに追加します


## ビルド

R2P2 のビルドに必要なもの(R2P2 の README を参照)と、GCC 15 (arm-none-eabi) を使います。古い GCC では、コードが遅くて
シンセが間に合わないことがあります。PicoRuby 4.1.0 のソースのフォルダで:

    ruby .../spms1_type2/picoruby-spms1_type2/install.rb .
    rake r2p2:femtoruby:pico2:prod

- PicoRuby は `r2p2:picoruby:pico2:prod`、Pico 2 W は `pico2_w` (まだビルドしていません)
- PicoRuby が配布している UF2 にはシンセが入っていません。また、FemtoRuby の UF2 は初代 Pico (RP2040) 用で、シンセは
  動きません。上の手順で Pico 2 用にビルドしてください
- "install.rb" は、各 "build_config/r2p2-*-pico2*.rb" に 1 行、R2P2 の "CMakeLists.txt" の終わりに 1 行を足します。`--remove` で
  取り除きます。コピーはしないので、このフォルダは動かさないでください
- "example/app.rb" を "/home/app.rb" としてアップロードすると、起動時に動きます (R2P2 4.1.0 には USB ドライブがないため、
  PicoModem に対応したコンソールか、PicoRuby の "mrbgems/picoruby-picomodem/tools/picomodem.rb" を使います)。デフォルトパッチを MIDI で送り、
  UART MIDI IN (GP5) をシンセに中継します。MIDI が来るまではフレーズを鳴らします。表を書き換えると音が変わります


## クラス SPMS1

- `SPMS1.new` でシンセを始めます。シンセは 1 つで、もう一度 `new` しても、最初の出力のまま同じものです
  (エディタから実機に送ったスクリプトでは、最後の `new` の出力になり、`audio` を省くと UF2 ファイルの出力になります)
    - `SPMS1.new(audio: :i2s, data_pin: 9, bclk_pin: 10, mute_off_pin: 22)`: I2S。指定しなければこれで、ピンもこの値です
    - `SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)`: PWM オーディオ (DAC 不要)
- `note_on(note, velocity)`、`note_off(note)`、`control_change(number, value)`、`program_change(program)`、`pitch_bend(value)`、
  `nrpn(msb, lsb, value)`: チャンネル 1 に送ります。空きがない間は待ちます
- `write(str)` は MIDI のバイト列を受け取り、受け取った数を返します。ほかに `putc(ch)`、`writable`、`flush` (UART に合わせたもので、何もしません)
- `status` は Hash で、`:max_us` は前回の呼び出しからの、バッファ 1 つを作る最長の時間(`:budget_us` 未満であること)、
  `:underruns` は音切れの回数です



## mruby と mruby/c

R2P2 を使わない例が "example/pico_sdk" です。Pico SDK だけで作るプログラムで、"main.c" が core 0 で "script.rb" を、mruby 4.1.1 または mruby/c で
動かします。そのフォルダで:

    cmake -S . -B build -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=... -DMRBC=/path/to/mrbc -DSPMS1_VM=mruby
    cmake --build build -j

- mruby/c は `-DSPMS1_VM=mrubyc` です。UF2 ファイルは "build/spms1_script.uf2" です
- 実機 (Pico 2) で、mruby と mruby/c のどちらも、I2S で確認しています
- 自分のプログラムで使うときは、"main.c" と "CMakeLists.txt" のように:
    - シンセ: CMakeLists.txt の終わりで "r2p2.cmake" を `include` します
    - mruby: このフォルダは mruby の build_config の gem (`conf.gem`) にもなり、初期化は mruby が呼びます。または、"src/spms1.c" を
      プログラムと一緒にビルドして、`mrb_picoruby_spms1_type2_gem_init` を呼びます
    - mruby/c (gem の仕組みなし): `SPMS1_MRUBYC` を定義して "src/spms1.c" をビルドし、`mrbc_init_class` のあとで `mrbc_spms1_type2_init` を呼びます
    - クラス "mrblib/spms1.rb": mruby の gem なら組み込まれます。それ以外は、スクリプトと一緒にコンパイルします (`mrbc -B... spms1.rb script.rb`)
    - `sleep_ms`: クラスが空きを待つのに使います。VM になければ、プログラムで定義します
    - `require 'spms1_type2'` は要りません


## 注意

- フラッシュの終わりは R2P2 のファイルシステムなので、Save は何もしません。パッチは、サンプルのようにスクリプトに書いておきます
- R2P2 がファイルを書いている間も音は続き、MIDI は待ちます
- シンセは RAM を約 130 KB、フラッシュを約 270 KB 使います
- Ruby に残る RAM は、VM 自身が使う分も含めて、FemtoRuby で約 254 KB、PicoRuby で約 269 KB です。スクリプトに必要な量は次の
  とおりです (PC の 32 ビット版での測定で、実機ではもっと使います):

  | スクリプト | FemtoRuby | PicoRuby |
  | :-- | --: | --: |
  | "example/app.rb" | 198 KB | 326 KB (入らない見込み) |
  | 同じものを PC でコンパイル (app.mrb) | もっと少ない | 224 KB (実機で動作) |
  | PRMC-1 (type-9) を PC でコンパイル | 116 KB | 283 KB (入らない見込み) |

- PC でコンパイルするには、PicoRuby のソースのフォルダで `build/r2p2-picoruby-pico2/bin/mrbc -o app.mrb app.rb` とし
  (FemtoRuby は `r2p2-femtoruby-pico2`)、"/home/app.rb" の代わりに "/home/app.mrb" として置きます
- picoruby-psg も core 1 を使うため、同時には使えません
