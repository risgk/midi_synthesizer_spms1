MIDI Synthesizer SPMS-1 (type-2): 開発
======================================

- [README](./README.ja.md) / [English](./spms1_development.md)


## デバッグプリント

- USB CDC (同じケーブルで USB MIDI と並ぶシリアルポート)
- 代わりに UART も使えます: `SPMS1_DEBUG_PRINT_USE_USB_SERIAL` をコメントアウトしてください
    - 速度: 115200 bps
    - GP0 ピンと GP1 ピンを UART0 TX と UART0 RX に使います
- デフォルトで有効です (`SPMS1_USE_DEBUG_PRINT`)。出力は core 0 が行うので、シンセへの影響はわずかです
- core 0 のループ 256 回 (約 0.3 秒) ごとに表示します:
    - `min` と `max`: 64 サンプルのバッファ 1 つの処理時間 (us)。前回の表示からの値で、持ち時間は 1333 us です。
      `min` はシンセだけの時間で、`max` との差は core 0 や割り込みからの干渉です
    - `gc roots` と `peak`: 使っている GC ルートの数 (サンプリング)。`sp_gc_roots` の大きさを決める目安です。続く
      `midi queue` は、前回の表示から、1 つのポートで core 1 を待っていた MIDI の最大のバイト数です
    - `underruns`: 起動から出力の DMA がシンセを追い越した回数。音が鳴っていればそのたびにクリックが
      聞こえます。0 のままであるべきです。出力への書き込みは `min` と `max` が測る範囲の後にあり (PWM Audio で
      1 バッファ約 40 us、I2S ではそれより少ない)、バッファが持ち時間を超えたことはまずここに現れます。続く `clock` はシステムクロック (kHz)
    - `patch` (1 行空けて): シンセのパッチ (チャンネル 1) の名前。その下の行の `#0`-`#7` は保存したプログラムの名前 (なければ "---") で、
      1 回の表示で 1 つずつ書き換え、約 2 秒で一巡します。表示は毎回同じバイト数で、何が変わっても core 0 の負荷は同じです


## 実行時の構成

- core 1 がシンセ (`Spms1.process_buffer`、RAM 上) を動かします。64 サンプル (48 kHz で 1.33 ms) のバッファごとに処理し、
  出力には 2 バッファを積みます。64 のままにしているのは、小さくするとサンプルあたりの負荷が増え、core 0 からの
  干渉に対する余裕も減るためです
- バッファ 1 つの処理は、平均で 1333 us 未満であれば足ります。それを超えるのはときどきだけにします。遅いバッファの
  遅れは出力に積んだバッファが吸収しますが、長くは続きません。出力に書き込むコードもシンセと同じく RAM に置く必要が
  あります。サンプルの丸めにフラッシュ上のライブラリ関数 `lroundf` を呼んでいたときは、PWM Audio で 1 バッファ 1255 us
  でも出力の DMA が 1 秒に数回シンセを追い越していました。`max` には現れませんでしたが、core 0 がフラッシュを使うときに
  この呼び出しが待たされていたためです。1 命令の切り捨てに替えて `underruns` は 0 になりました。どんな入力でも処理時間が
  ほぼ同じになるよう作っているので (「モジュールの書き方」を参照)、見るべきは最大値で、超えたことがあるかは
  `underruns` で分かります
- バッファの処理は、フラッシュのコードもデータも使いません。core 0 がフラッシュを使っても、シンセが待たされないようにするためです。
  `Spms1.process_buffer` とそこから呼ぶものは `.time_critical` (RAM) にあり、さらに次のようにしています
    - `memset` (GC ルートのフレームを消すために GCC が自動で呼びます) は、"spinel_rt_mcu_head.h" で名前を差し替え、RAM の
      `spms1_ram_memset` ("spms1_synth.cpp") にしています
    - ランタイムの `SP_GC_SLOT_PTR` は、"spinel_rt_mcu_cold.h" でメンバを 1 つずつ代入する形に定義し直しています。元の複合リテラルでは、
      GCC がひな型をフラッシュに置くためです
    - `loop1` は、フラッシュの `setjmp` を呼ぶ `Spms1_main_try` に 1 回だけ入り、その中で全部のバッファを処理します
      ("spms1_run.h" の `spms1_process_buffers`)

  `sh sim_load/estimate.sh` が、フラッシュから使ったものを表示します。なければ `from the flash: nothing` です (出力に書き込むコードは
  動かしません)。例外は、Load、Save、Reset などのメッセージで行う処理です
- core 0 は USB MIDI と UART MIDI のバイトを、届いていて入るだけそれぞれのキューに渡し、1 ms 休みます (`delay(1)`)。
  core 1 が次のバッファの最初に、Ruby でパースして処理します (「Ruby の MIDI 処理」を参照)
- Mute (NRPN 117/0) は出力を 4 ms でフェードアウト・インし、少なくとも 9 バッファ無音を保ちます。コーラスと
  リミッターの先読みはこの間に流れ切ります。モジュールは動き続けます
- Save (NRPN 117/2) は出力が無音になってから core 0 が書き込みます。core 1 はイメージを RAM に用意して頼むだけで、
  スケッチがループで呼ぶ `spms1_task` が、フラッシュのそのプログラムのセクターを、違いがあれば消去して書き込みます。
  その間 (約 50-100 ms) core 0 は止まりますが、シンセは RAM だけで動き続けます。書き込み中はフラッシュを読めないので、
  終わるまで core 1 は MIDI を受け取らず、プログラムも切り替えません (`get_midi_storing`)。頼むときに呼ぶ関数も RAM に置いています。
  8 つのプログラムは 1 つ 4 KB のセクターで、フラッシュの末尾にあるファイルシステム (なし) と EEPROM のセクターの
  手前の 32 KB です。EEPROM のセクターは使いませんが、v0.8.0 より前に Save で保存したパッチは、#0 を保存するまで
  #0 として読み込みます。スケッチがこの領域にかかる場合は何も保存しません。保存イメージとそのチェックは
  "spms1_midi_state.h" に説明があります
    - フラッシュの割り当ては、ビルドのとおり (Flash Size 4MB、ファイルシステムなし: `flash=4194304_0`、ボードの
      デフォルト) のままにします。プログラムはファイルシステムの手前に置くので、ファイルシステムに場所を取るビルドでは
      別の場所を探して見つけられません。保存したプログラムは、上書きされるまで元の場所に残ります
- プログラム・チェンジ #0-15 では出力をフェードアウトし、無音になってから core 1 がそのプログラムを
  読み込み (`load_program_patch`、バッファを書いた後)、Mute と同じく 11 ms 無音に保ってからフェードインします。
  読み込みは v0.8.0 で約 71 us (`sh sim_load/estimate.sh --program-load`) で、無音の間に 1 バッファに 1 回までです。
  次のバッファの開始がその分遅れますが、リングバッファが吸収します


## PC シミュレーター

C のホスト ("sim_spinel"、"sim_render"、"web" の SPMS-1 Web) は、スケッチ自身の "spms1_midi_state.h"
("spms1_main.rb" が読むテーブル) で MIDI を扱うので、そこを変えれば実機とすべてのホストに一度に反映されます。
Ruby のパーサーとハンドラも同じものを、シンセと一緒に Spinel でコンパイルして動かします (「Ruby の MIDI 処理」を参照)。
シグナルバスと実行順もスケッチの "spms1_bus.h" のものを、CC の値と NRPN のテーブルの読み出しも
"spms1_midi_state.h" が読み込む "spms1_midi_read.h" のものを使います。"sim_cruby" は
両方を Ruby で書いた写しを "sim_cruby/spms1_c_midi.rb" に持っています。

シミュレーターは Windows で開発・テストしています。macOS と Linux は、各 API に沿って書いてはいますが、
試せる環境が手元にないため、ベストエフォートでの対応です。GitHub Actions のワークフロー
("SPMS-1 (type-2) Build (UF2 and Web)") で、Windows、macOS、Linux での sim_spinel と sim_render のビルドとオフライン・
レンダリング、Linux での CRuby との比較を確認しています。どちらもオーディオや MIDI のハードウェアでは
試していません (Linux では、sim_spinel を MIDI デバイスの代わりの FIFO と、音声用の ALSA の file
プラグインで一度動かしました)。

- Spinel 出力 (実験的): "sim_spinel" -- "spms1" の "spms1_main.c" とランタイムを、変更せずに Windows、macOS、
  Linux 向けにビルドし、リアルタイムで動かします。音声は PortAudio で出力し、MIDI は WinMM、CoreMIDI、
  または ALSA の raw MIDI デバイス ("/dev/snd/midiC*D*") で受けます。`sh sim_spinel/build.sh` でビルドし
  (Windows は Git Bash 上の MinGW gcc、macOS は clang、Linux は cc)、
  `build/sim_spinel/spms1_sim --midi-in NAME` で起動します。`--list` で MIDI 入力の一覧を表示します
    - ビルドの最初に、PATH 上、Windows では WSL の中にある Spinel で "spms1_main.c" を生成し直します。
      その際 "spms1/sig" の型シードを渡します。`--no-spinel` を付けるか、Spinel が見つからなければ、
      今ある "spms1_main.c" をビルドします
    - PortAudio は実行時に読み込みます。PortAudio プロジェクトの配布はソースのみなので、Windows では
      RubyInstaller の MSYS2 に `ridk exec pacman -S mingw-w64-ucrt-x86_64-portaudio` で入れ
      (シミュレーターはそこを探します)、macOS では `brew install portaudio`、Linux ではディストリビューションの
      パッケージ (Debian と Ubuntu では `sudo apt install libportaudio2`) で入れます。
      `SPMS1_PORTAUDIO_DLL` で任意のパスを指定することもできます
    - Linux: `--host alsa` か `--host jack` で PortAudio のホスト API を選びます (省略時は PortAudio の既定)。
      USB の MIDI キーボードやインターフェースは raw MIDI デバイスとして見えます。ALSA シーケンサーの
      ソフトウェアのポート (仮想キーボードなど) には raw MIDI デバイスがないので、使えません
- CRuby (実験的): "sim_cruby" -- "spms1_main.rb" そのものを CRuby で動かします。PortAudio は上と同じく
  入れたものを ffi gem 経由で使い、MIDI 入力は Windows では WinMM、macOS では unimidi gem で受けます:
  `ruby sim_cruby/spms1_sim.rb --midi-in NAME`。デフォルトのパッチはインタプリタではリアルタイムに
  間に合いません
    - オフライン (gem 不要): `ruby sim_cruby/spms1_render.rb` は下の "sim_render" と同じオプションを取り、
      "spms1_render_cruby.wav" に書き出します。`ruby sim_cruby/spms1_compare.rb A.wav B.wav` で 2 つの
      レンダリングを比べます
- Spinel 出力のオフライン・レンダリング: "sim_render" -- "sim_spinel" と同じく "spms1_main.c" と
  ランタイムを改変せずにビルドし、シンセ全体を実時間より速く動かして WAV ファイル (48 kHz、24 bit、
  ステレオ) に書き出します。シグナルバス、実行順、NRPN テーブルがすべて動くので、結線も実機と同じに
  鳴ります。必要なのは C コンパイラだけで、Linux、macOS、Windows (Git Bash 上の MinGW gcc) で動きます:
  `sh sim_render/build.sh` の後に `build/sim_render/spms1_render`
    - `--patch FILE`: エディタから Format "MIDI bytes (hex)" でコピーしたパッチ (';' 以降はコメント)。
      シンセがデフォルトのパッチを書いた後に、電源投入後に送ったパッチと同じく取り込まれます
    - `--score FILE`: 演奏する MIDI。1 行に 1 つずつ、秒単位の時刻と 16 進のバイト列を書きます
      (例: `1.5 80 3C 40`)。省略すると、ノート 60 を 0 秒から 1 秒まで鳴らします
    - `--seconds N` (デフォルト 4) と `--out FILE` (デフォルト "spms1_render.wav")
    - ピークとサンプルのハッシュを表示するので、2 つのレンダリングの違いがすぐ分かります。
      エディタの "Bass Lead" パッチは、パッチなしと同じハッシュになります。GCC と clang は同じ結果になります
      (Float のリテラルが C の中で float になっているため: `SP_FLT`)
    - GC も確認し、次のどちらかに反すると終了コード 1 で終わります ("compare_with_cruby.sh" と
      GitHub Actions のワークフローも失敗します): シンセが鳴っている間に何も確保しないこと
      (実機では GC が音を途切れさせます)、newlib ポートが MCU 向けに決めた `sp_gc_roots` の
      大きさ (`SP_GC_STACK_MAX`) を超えて GC ルートがヒープに置かれないこと。前のリリースがボックス化しなかった値を
      ボックス化するリリースは前者で分かります。後者は実機に負担をかけないよう、ここでだけ
      `SP_GC_ROOT_OVERFLOW_CHECK` 付きで確認します
    - ビルドは "sim_spinel" と同じく、先に Spinel で "spms1_main.c" を再生成します (`--no-spinel` で省略)
    - `sh sim_render/compare_with_cruby.sh [--patch FILE] [--score FILE] [--seconds N]` は、同じパッチと
      スコアをこれと、"spms1_main.rb" そのものを動かす CRuby とでレンダリングして比べるので、Spinel が
      作った C が Ruby の書いたとおりに動くかが分かります。比較は短時間スペクトルで、信号に対する相対値です:
      float (Spinel の出力) と double (CRuby) ではオシレータの位相が少しずつずれ、サンプル単位では
      差が出ますが、スペクトルには出ません。精度による差は約 -35 dB 以下、結線の違いや CC 値の 4 段階の
      違いは -10 dB 以上になります。判定の上限は -25 dB です (`ruby sim_cruby/spms1_compare.rb --limit DB` で変更)。
      例外はコーラスです。LFO の位相のずれが、揺らしている遅延時間のずれになるので、レンダリングの数秒後に
      弾いた高い音は、精度の差だけで -25 dB を超えることがあります (6 秒後の C7 で約 -21 dB)。通す必要のある
      レンダリングは 4 秒程度にするか、コーラスの Mix か Depth を 0 にして外してください


## Ruby の MIDI 処理

MIDI のパースと処理は Ruby で書かれ、シンセと一緒に Spinel でコンパイルします。実機では core 1 で動き、sim_spinel、
sim_render、SPMS-1 Web でも同じものが動きます。ホストはバイトを渡すだけです。

- "spms1/spms1_midi_parser.rb": バイトからメッセージへ。シンセが各バッファの最初に呼ぶ `midi_receive` は、全ポートから
  順に、合わせて 16 バイトまで受け取ります (毎秒 12,000 バイトで、MIDI ケーブルの約 4 倍)。SysEx の値は 1 バッファに
  16 個ずつ書き、パッチ全体の処理 (Reset、Save、Load、Clear) の後は 8 バッファの間、次のバイトを受け取りません。
  残りはキューで順番を待つので、MIDI が続いてもバッファの持ち時間を超えません
- "spms1/spms1_control.rb": ハンドラ。シンセが読む "spms1_midi_state.h" のテーブルを埋めます。対象は、ノート (1 音の
  レガートを含む)、CC (NRPN と Channel Mode を含む)、システムのエントリ、プログラム・チェンジ、ピッチベンド、NRPN の値と
  名前の SysEx です
- テーブルと、パッチ全体の処理 (Reset、Save、Load、フラッシュ) は C に残し、ハンドラはモジュール `Host`
  ("spms1/spms1_control_host.rb" で `ffi_func` で宣言) から呼びます。そのメソッドは "spms1_midi_state.h" にある
  同じ名前の C の関数です
- ポート (USB、UART、スクリプト) はメッセージ単位でマージします。キューとパーサーはポートごとにあり、あるポートの
  メッセージの途中に別のポートのメッセージが来てもかまいません
- "sim_cruby" も同じ .rb ファイルを CRuby で動かします。テーブルと `Host` は Ruby で書いたもの
  ("sim_cruby/spms1_c_midi.rb") です。.rb ファイルを変えたら、シンセのものと同じく "spms1/spms1_main.c" を作り直します


## API

"spms1/spms1_synth.h" は、このシンセを別のプログラムの部品として使うためのものです。`spms1_start` が core 1 で
シンセを始め、`spms1_midi_write` が MIDI のバイトを送り、core 0 のループから頻繁に呼ぶ `spms1_task` が Save をフラッシュに
書き込みます。シンセへの指示はすべて MIDI なので、必要なのはこの 3 つだけです。`spms1_midi_read` はシンセが送り返すもの (Dump)、`spms1_get_status` はデバッグプリントに出る値を返します。

- 実機 (Arduino-Pico) では "spms1/spms1_synth.cpp" が実装し、"spms1/spms1.ino" はその上のプログラムです (USB MIDI、
  UART MIDI、デバッグプリント)。シミュレーターと SPMS-1 Web では "spms1/spms1_synth_host.h" が実装します
- Ruby のプログラムには、PicoRuby の UART と同じ形の `write` を持つクラス `SPMS1` (gem の "picoruby-spms1_type2/mrblib/spms1.rb") があります。
  それが呼ぶ関数は "spms1/spms1_synth_ruby.c" (mruby と mruby/c) で、gem とスケッチで共通です。"picoruby-spms1_type2/example/midibase.rb" を足すと
  picoruby-midibase の出力先になります
- "picoruby-spms1_type2" は、シンセを PicoRuby と FemtoRuby (R2P2) の gem にしたもので、Pico SDK の上の mruby と mruby/c でも使えます ("picoruby-spms1_type2/README.ja.md" を参照)
- 自分でフラッシュに書き込むプログラムは、`spms1_flash_begin` と `spms1_flash_end` の間で書き込みます。その間、シンセは
  RAM にあるものだけで動き、MIDI は待ちます
- Arduino なしで、Pico SDK だけでもビルドできます。"pico_sdk/CMakeLists.txt" が、"spms1_synth.cpp" を "pico_sdk/main.c"
  (スケッチと同じことをするプログラム) と一緒にビルドします (コマンドは README.ja.md の「改造に必要なソフトウェア」を参照)
    - エミュレータでは、音も、音声出力のレジスタに書く値も、スケッチと同じです
    - GCC 15 (Raspberry Pi のツールが Pico SDK 2.3 と一緒に入れるもの) を使ってください。負荷はスケッチとほぼ同じです。
      一部の Linux ディストリビューションに入っている GCC 13 では、予算をほぼ使い切ります
- Save は、フラッシュの最後の 4 KB のセクタより手前に書き込みます。そこを別のもの (ファイルシステムなど) に使う
  プログラムでは、`SPMS1_NO_SAVE` を付けてビルドします ("spms1_synth.h"、または Pico SDK で `-DSPMS1_NO_SAVE=ON`)。Save はなくなり、
  フラッシュには触りません


## C か Ruby のフレーズ

フレーズを演奏する、API を使うテスト用のプログラムです。MIDI を 1 つのポートとして送り、他の MIDI と
マージされます。同じフレーズを 3 通りで用意し、そのうち 1 つをビルドします。出力はビット単位で同じです:

| `SPMS1_SCRIPT_VM` | `SPMS1_SCRIPT_VM` | ファイル | フラッシュ | RAM | ノート 1 つのオンかオフ |
| :-- | :-- | :-- | --: | --: | --: |
| `..._NONE` (デフォルト) | `c` | "spms1_phrase_c.c" | 1 KB 未満 | 0.1 KB 未満 | 約 50 命令 |
| `..._MRUBYC` | `mrubyc` | mruby/c で "spms1_phrase.rb" | 39 KB | 48 KB (うち 32 KB は VM のメモリ) | 約 10,000 命令 |
| `..._MRUBY` | `mruby` | mruby で "spms1_phrase.rb" | 210 KB | 129 KB (うち 128 KB は VM のメモリ) | 約 10,000 命令 (GC が入ると 60,000) |

(RP2350 向けの値で、スケッチの ELF をエミュレータで動かして得たものです。実機では測っていません)

- シミュレーター: `sh sim_render/build.sh` (または "sim_spinel/build.sh"。ほかのものは前に `SPMS1_SCRIPT_VM=mrubyc` など) のあと `--test-phrase`
- SPMS-1 Web: `node spms1_web_build.js` (`SPMS1_SCRIPT_VM` も同じ) のあと、ブラウザのコンソールで `Spms1WebSynth.setPhrase(true)`
- 試験用で、スケッチには入りません。スケッチでは、プログラムを C++ で "spms1.ino" の `loop()` に書くか、Ruby のスクリプトで書きます (下の「Ruby の
  スクリプト」を参照)。
- mruby/c と mruby は、同じスクリプト、同じバイトコードを使います。クラス `SPMS1` は gem のものです
  ("picoruby-spms1_type2/mrblib/spms1.rb" と "spms1_synth_ruby.c")
- `sleep_ms` は、VM を命令と命令の間で止めて時間を返します (mruby では gem の mruby-task を使います)。ホストが
  繰り返し呼ぶ `spms1_script_run` が、時間になると再開します
- mruby は "spms1/src/mruby" に、1 つにまとめたもの (amalgamation、2 ファイル) を置いています。mruby 4.1.1 から
  `sh mruby_mcu/update.sh <mruby のフォルダ>` で作りました。設定は "spms1_mruby_config.h"、gem は
  "mruby_mcu/build_config.rb" にあります
- "spms1_phrase.rb" か gem のクラスを変えたら `sh spms1/script_gen.sh` を実行します (mruby 4.x の
  mrbc を PATH に置くか `MRBC=...`。置いてあるものは 4.1.1 で作りました)。バイトコード
  "spms1/spms1_phrase_bytecode.c" を書き出します。ここに置いておくので、ビルドに mrbc は要りません
    - mrbc は、Ruby をバイトコードに変換する [mruby](https://github.com/mruby/mruby) のコンパイラです。GitHub Actions の
      ワークフロー (Linux) と同じく、Git、Ruby (rake を含む)、C コンパイラでソースからビルドします:

      ```
      git clone --depth 1 -b 4.1.1 https://github.com/mruby/mruby.git
      cd mruby
      rake
      ```

      そのあと "spms1_type2" で `MRBC=<mruby のフォルダ>/build/host/bin/mrbc sh spms1/script_gen.sh` を実行します
    - macOS では `brew install mruby` に mrbc が入っています (2026 年 12 月時点で 4.1.1)。Windows 向けは、mruby のリリースは
      ソースで、MSYS2 のパッケージは 3.4.0 (2026 年 12 月時点) です。3.4.0 のバイトコードは、ここの mruby/c が読む形式
      (mruby 4.x の RITE0400) より古いものです。ビルドを試したのは Linux だけです
    - Windows では、WSL の中で Linux と同じく mrbc をビルドし (Ubuntu なら先に `sudo apt install git ruby rake build-essential`)、
      `script_gen.sh` も WSL の中で、同じチェックアウトの "spms1_type2" (例: "/mnt/c/" の下) から実行します。Windows 用の mrbc は
      要りません。Spinel も WSL の中のものを使えます (上の "sim_spinel" を参照)
- mruby/c は "spms1/src/mrubyc" に取り込んでいます。どのコミットか、何を変えたか ("vm_config.h" の先頭の設定と
  "hal.h") は、その README にあります。更新したら `ruby mrubyc_mcu/mark_ram.rb` を実行します。スクリプトが core 0 で通る
  mruby/c の関数に、実機で RAM に置く印 (`MRBC_RAM_FUNC`) を付け直します。実機で使うときのためです。フラッシュ上では
  core 1 と共有する XIP キャッシュを通るため、v0.16.0 の MIDI ハンドラでは core 1 の `max` が約 17 us 増え、RAM に置くと
  約 6 us でした


## Ruby のスクリプト

ユーザーの Ruby のスクリプトを mruby/c か mruby で動かし、シンセを鳴らしたり、MIDI を受け取ったりします。
エディタの Script タブと、実機の core 0 で、同じスクリプトが動きます。

- "spms1.ino" の `SPMS1_USE_SCRIPT` でオン (デフォルト) とオフを切り替えます。C++ だけで書くならオフにします。core 0 で動きます。デバッグプリントには
  `script` (動いていれば 0) と、最長の呼び出し時間 (us)、最後に表示した行が加わります
- クラス: `SPMS1` ("picoruby-spms1_type2/mrblib/spms1.rb") と、`SPMS1::MIDIIn`、`GPIO`、`ADC`、`PWM`、`I2C`、`UART`、`Time`、`Machine` ("spms1/spms1_script.rb" と "spms1_script.c")。
  `SPMS1::MIDIIn` 以外の名前は PicoRuby に合わせ、メソッドはその一部です。クラスは、スクリプトと一緒に毎回コンパイルします
- `SPMS1.new` で、音声出力 (I2S か PWM Audio) とピンを選べます ("picoruby-spms1_type2/README.ja.md" を参照)。`audio` を省くと、スケッチの出力になります。
  スケッチには両方が入っていて (`SPMS1_PWM_AUDIO_BY_CONFIG`)、`SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` は、どちらをスケッチの出力にするかです
    - 今と違う出力を選ぶと、シンセが動いたまま切り替わります (`spms1_set_audio`)。その間、core 1 はバッファとバッファの間で待ちます
    - 電源を入れた後、シンセを始めるのはスクリプトの `SPMS1.new` です。それまで、音声出力のピンには何も出しません。
      そのため、`SPMS1.new` を呼ばないスクリプトでは、止まった後も音が出ません。スクリプトがないときは、スケッチが自分の出力で始めます
    - スクリプトがすでに使っているピンや、UART MIDI のピンは選べず、例外になります。`SPMS1.new` は、GPIO などより先に書いてください
- `SPMS1::MIDIIn.new` から、すべての入力の MIDI (クロック、スタート、コンティニュー、ストップも) をスクリプトが受け取り、シンセに渡します。SysEx、NRPN と RPN、チャンネルモードメッセージは、
  いつも直接シンセに届きます。スクリプトが終わった後は、すべて直接届きます。スクリプトが `SPMS1::MIDIIn.new` か `UART.new` を呼ぶまで、ノートオンはシンセに届きません (MIDI を始めないと音が出ません)
    - `read` で読めるのは、ノート、CC、プログラム・チェンジ、ピッチベンド、アフタータッチと、クロック、スタート、コンティニュー、ストップです。スクリプトで書き換えたり、捨てたり、増やしたりできます
    - SysEx、NRPN と RPN (CC#6 と CC#98-101)、チャンネルモードメッセージ (CC#120-127、オールノートオフなど) は読めません。エディタは SysEx と NRPN で音色を編集するので、
      どんなスクリプトが動いていてもエディタを使えるように、分けています
    - これらも扱いたいときは、`UART` で UART MIDI を受け取ります。すべてのバイトがそのまま届くので、メッセージへの区切りはスクリプトで行います
    - スクリプトから音色を変えるには、`synth.nrpn(msb, lsb, value)` と `synth.control_change(number, value)` を使います
    - シンセが鳴るのは MIDI チャンネル 1 で、`read` では全チャンネルのメッセージが読めます。別のチャンネル (ここでは `RX_CHANNEL = 2`) で弾くには、スクリプトでチャンネルを変えます。
      エディタの MIDI Channel は 1 のままにします。`read` で読めないもの (オールノートオフなど) のチャンネルは変わりません

      ```ruby
      while message = midi_in.read
        status, data_1, data_2 = message
        if status < 0xF0
          next if (status & 0x0F) != RX_CHANNEL - 1  # ほかのチャンネルは捨てる
          status &= 0xF0                             # チャンネル 1 に変える
        end
        synth.message(status, data_1, data_2)
      end
      ```

- `UART.new(baudrate: 31_250)` は UART MIDI を使います。入力はスクリプトだけに生のバイトで届き、書いたものは出力に出ます。
  USB MIDI は、今までどおりシンセ (または `SPMS1::MIDIIn`) に届きます。`baudrate` は 1200 から 115200 までで、
  PicoRuby と同じく、省くと 9600 です。MIDI には `baudrate: 31_250` と書いてください。スクリプトが終わった後も、速度はそのままです
- `I2C#read` に書くバイトを添えると (`i2c.read(address, 1, register)`)、PicoRuby と同じく、間に STOP を入れずに続けて読みます (リピーテッドスタート)。
  STOP が必要かもしれない部品 (Unit 8Angle など) では、`write` と `read` を別々に呼んでください
- `SPMS1::MIDIIn` と `UART` の使い分け: どちらも UART MIDI を始めるので、片方で足ります
    - `SPMS1::MIDIIn` は SPMS-1 だけのクラスです。USB MIDI と UART MIDI の両方を、1 メッセージずつ `[status, data_1, data_2]` で受け取ります。出力はありません。
      弾いたものを加工したり、何かを加えたりするスクリプトに使います
    - `UART` は PicoRuby に合わせたクラスです。UART MIDI だけを、生のバイトで送受信します。MIDI OUT に音源をつなぐときや、PicoRuby でも動かすスクリプトに使います
    - 両方を使うと、UART MIDI の入力は `UART` に、USB MIDI は `SPMS1::MIDIIn` に届きます
    - `read` はこまめに、`nil` になるまで呼び、間の sleep は短くします (`sleep_ms 1` から `10` くらい)。`SPMS1::MIDIIn` に読まないメッセージが 128 個たまると、次に読むまで
      MIDI 入力が待たされ、エディタからの操作も届きません。UART MIDI は待たせることができないので、入りきらない分は失われ (上限の速さで届き続けると約 0.2 秒で)、音が鳴ったままになることがあります。
      まったく読まないスクリプトを送ってしまったときは、電源を入れ直し、演奏する前に、別のスクリプトを送るか "Clear Device" をします
- スクリプトが動いている間、UART MIDI を始めるのは `SPMS1::MIDIIn.new` か `UART.new` です。ピンは GP4 (TX) と GP5 (RX) で、`SPMS1::MIDIIn.new(txd_pin: 12, rxd_pin: 13)` のように選べます。
  どちらも使わないスクリプトでは、止まった後も GP4 と GP5 が空きます。スクリプトがないときは、スケッチが自分のピンで始めます
    - そのため、どちらも使わないスクリプトが動いている間は、別のスクリプトを USB でしか送れません
    - `SPMS1::MIDIIn.new` だけなら、速度は MIDI の 31250 です。ピンと速度は 2 つのクラスで共通なので、`UART.new` の後の `SPMS1::MIDIIn.new` は、`UART.new` で決めたものを引き継ぎます
- エディタ: mruby 4.1.1 の mrbc でコンパイルし、スケッチの mruby/c で動かします。どちらも WebAssembly です ("web/spms1_web_script_*")。
  部品の代わりに、つまみ、ボタン、LED と、I2C の Unit 8Angle と Unit ByteSwitch が画面に出ます
- 実機: "Send to Device" で、バイトコードを SysEx で送ります (メッセージは "spms1_script_loader.c" を参照)。core 0 が、CRC-32 と、スクリプトから
  呼べるもののバージョン (`SPMS1_SCRIPT_VERSION`) を確かめ、フラッシュに書き込んで動かします。電源を入れたときにも動きます
    - スクリプトは 1 つで、約 32 KB までです。Save で保存した音色の手前の 32 KB に置きます。書き込み中もシンセは鳴り続けます
    - 受信中は、VM のメモリを受信に使うため、スクリプトは止まります。最後まで届かないと 3 秒後に捨て、保存してあるものが再び動きます
    - タイマーで 2 ms ごとに MIDI の処理へ戻り、メモリ不足のときは止まるだけなので、いつでも別のものを送ったり、消したり ("Clear Device") できます
    - スクリプトの実行中に実機がクラッシュしたときや、C の処理が 10 秒続いたときは、スクリプトなしで再起動します。スクリプトはフラッシュに残り、次に電源を
      入れたときにまた動きます。それまでは、スクリプトがピンに何をつないでいたか分からないため、オーディオ出力と UART MIDI は始まりません。別のスクリプトの送信と
      "Clear Device" は USB MIDI でできます
- エディタを使わない場合: "Save .c" で保存したファイルを "spms1/spms1_script_bytecode.c" と置き換え、"spms1_script_vm.h" の
  `SPMS1_RUN_BUILT_IN_SCRIPT` のコメントを外してビルドします。フラッシュにスクリプトがないときに動きます。置いてあるものは、MIDI をそのまま渡す
  "spms1_script_default.rb" のものです。`sh spms1/script_gen.sh` が、フレーズのものと一緒に書き出します
- 実機の VM は mruby/c です。"spms1_script_vm.h" で、スケッチの `SPMS1_SCRIPT_VM` を `SPMS1_SCRIPT_VM_MRUBY` にすると mruby になります。スクリプト、バイトコード、
  クラス、"Send to Device" はどちらも同じです

  | | mruby/c (デフォルト) | mruby |
  | :-- | --: | --: |
  | フラッシュ | 54 KB | 220 KB |
  | RAM | 64 KB | 154 KB |
  | スクリプト用のメモリ | 32 KB | 128 KB |
  | sleep するだけのスクリプトの使用量 | 6 KB | 49 KB |
  | PRMC-1 (type-9) + SPMS-1 の使用量 | 16 KB | 67 KB |

    - mruby は使える Ruby の範囲が広く、mruby/c では動かない、名前がとても多いスクリプトや長いメソッドも動きます
    - mruby は、`Array#sort` や `Array.new` のように C から呼ばれるブロックの中では止まれません。そこでの `sleep_ms` は、終わった後に待ちます。10 秒続くと
      クラッシュの扱いです。mruby には専用のスタック (16 KB) があり、使い切ったときもクラッシュの扱いです
    - ブラウザでは mruby/c で動かします
- ハードウェアは "spms1_script_port.c" で扱います。スケッチが使っているピンは `ArgumentError` になります


## モジュールの追加

このシンセはフレームワークとして作られていて、音はその上に載るモジュールが作ります。

- "spms1/spms1_framework.rb": どのシンセでも共通の部分。ホストが提供する関数 (`Spms1::C`。
  "spms1_synth.cpp" と各シミュレーターが実装します)、MIDI からモジュールが受け取る値への変換、下の決まり事
- "spms1/spms1_main.rb": パッチを動かすループ。実行順、ルーティング、CC、ディスパッチ。
  大部分は patch_gen が書きます
- "spms1_patch.yaml" と "patch_gen": パッチのすべての番号と、各モジュールの配線
- モジュール ("spms1_osc.rb" など): それぞれ 1 つのクラス。MIDI のこともパッチのことも知りません

モジュールは、ループに何も手で書かずに追加できます。

1. クラスを "spms1" の中に、クラス名にちなんだファイル名で書きます。"spms1_" にクラス名を
   スネークケースにしたものを続けた名前で、`EnvGen` なら "spms1_env_gen.rb" です。いちばん小さい
   "spms1_amp.rb" から始めるとよいでしょう。クラスに必要なもの:
    - `initialize(sample_rate)`
    - パラメータごとの setter。バッファごとに 1 回、ソースの値で呼ばれます。値は YAML での指定に
      従ってユニポーラ 0.0..1.0 かバイポーラ -0.5..0.5 です。クランプして目標値として持ちます
    - `process(control_tick, input, ...)`。サンプルごとに 1 回、YAML に並べた順の入力で呼ばれ、
      メインの出力を返します。`control_tick` は 4 サンプルに 1 回 true で、全モジュールで同じ
      サンプルです。パラメータはここで `Dsp.smooth` により目標値へ平滑化します
    - それ以外の出力ごとのメソッド。`process` の直後に読まれます
2. "spms1_patch.yaml" の各一覧の、それぞれふさわしい位置に追加します。どの一覧も 0 から (モジュールは
   1 から) 欠番なしに順に番号を振り、patch_gen がこれを確認します。追加したあとは
   `ruby patch_gen/spms1_patch_gen.rb --renumber` で振り直せます:
    - `modules`: ID、`class`、`process` (`process` が受け取る順の入力のキー)
    - `signals`: 出力ごとのスロット。`module` と `output`、さらに `process` が返すもの以外の
      出力には、それを読むメソッドの `get`
    - `inputs`: 入力ごとのエントリ
    - `controls`: パラメータごとのエントリと、その setter の `set`
    - キーはラベルを大文字にし、語の間を `_` にしたものにします ("Pitch Mod 1 Pol" なら
      `PITCH_MOD_1_POL`)。これも patch_gen が確認します
    - 初期パッチで動かすなら `default_order` の動かしたい位置。モジュールはこの順に番号が振られます
3. `ruby patch_gen/spms1_patch_gen.rb` を (`--renumber` を付けて) 実行し、"spms1/spms1_main.c" を生成し直します
   (`sh sim_render/build.sh`)。そのあと音を確かめ (ルーティングするパッチファイルでレンダリング)、
   負荷を測ります (`sh sim_load/estimate.sh`)

patch_gen は、モジュールのファイルの `require_relative`、インスタンス、ルーティングと CC の読み出し、setter の呼び出し、
ディスパッチの `when` を "spms1/spms1_main.rb" に書きます。手で書いた場合と同じ
素直な直線的な Ruby なので、Spinel も同じものにコンパイルします。モジュールにかかるのは、
そのモジュール自身のコードの分だけです。そのうちパラメータの部分 (ソース、CC、setter。バッファごとに 1 回) は
独立した関数 `spms1_apply_parameters` に入り、同じく patch_gen が書く "spms1/spms1_parameters.h" が、
これを `Spms1.process_buffer` の外に置き (`noinline`)、RAM に置き、それ自体を flatten します。`Spms1.process_buffer` に
その flatten でインライン展開されると、これがレジスタに抱える値がサンプルごとのループを圧迫し、
パラメータを足すたびにループが長くなっていました。エディタと "spms1_patching.ja.md"、"spms1_patching.md" の NRPN の表にも反映されます。

### モジュールの書き方

バッファの実行時間は、何が来てもほぼ同じになるようにします。"sim_load" が全モジュールを動かして
測る時間が、どんなパッチ、CC、ノートが来てもバッファにかかる最長の時間になることを目指して、
モジュールはできるだけ次を守ります。

- 値によらず、毎サンプル、毎バッファ同じ処理をする。各パラメータの係数は毎バッファか毎コントロール
  ティック計算し、変わったときだけ計算することはしない
- 値で分岐しない。クランプは `Dsp.clamp(x, 0.0, 1.0)` で書く (実機では `vmaxnm.f32` と `vminnm.f32`
  の 1 命令ずつ、spms1/spms1_dsp.h)。値とゼロの大きい方は `C.float_max(x, 0.0)` で取る。三項演算子の
  入れ子 `(x < 0.0) ? 0.0 : ((x > 1.0) ? 1.0 : x)` や、以前の `x + x.abs` を使った形はこれより重く、
  すべて置き換えると出力はビット単位で同じまま、1 バッファ約 105 us 短くなりました (Cortex-M33 の
  エミュレーション)。`control_tick` での分岐はかまいません。全モジュールが同じサンプルで通り、測定には
  そのすべてが含まれます。ただし、それ以外の三項演算子が select になるかは GCC が決めます (「生成コードの確認」を参照)。インスタンス変数 2 つのように、読み込みが要る値の間で選ぶと
  分岐になることがあり、リテラル 2 つの間で選んでその結果を掛ける形なら分岐になりません
  (Amp のリミッターが速さを選ぶやり方)。ただし、それも確実ではありません。今のビルドでは、オシレータの
  位相の折り返し `x -= (x < 1.0) ? 0.0 : 1.0` が引き算を飛び越す短い分岐になっていて、位相が周期のどこに
  あるかによって、バッファごとに最大約 510 サイクル (3.3 us、0.3%) ばらつきます。周期がバッファより長い低い音で
  最も大きく (バッファ全体が折り返しの片側に収まることがあるため)、1 バッファに多くの周期が入る高い音で最も
  小さくなります。最大値は見積もりの max に表れます (`--note` で音を変え、`--buffers 40` で十分な数を測ります)。別の書き方 (`x -= x.to_i.to_f`、または GCC の分岐の推定を止める) にすると
  毎バッファ同じになりますが、46 us 以上重くなるので、そのままにしています
- カーブはクラスで一度作るルックアップテーブルと線形補間で求め、入力によって時間が変わる
  ライブラリ関数 (`Math.sqrt`、`Math.exp` など) は使わない
- 演奏中に何も確保しない。配列はすべて `initialize` で作る
- サンプルごとに番号で読み書きするものは、Array ではなくホストのメモリーに置く (spms1/spms1_dsp.h)。Array は、読み書きの
  たびに番号と凍結フラグを確認する。表は Array で作って `Dsp.set_table` で写し、`C.get_table` で読む。ディレイラインには
  専用の関数がある。すべて Array だったときは、バッファーあたり約 110 us 長かった (見積もり)。大きさは 2 のべき乗で、
  番号をそれでマスクするので、範囲外の番号は例外にならず折り返す
- サンプルごと、バッファごとのコードでは名前付き定数よりリテラルを使う。Spinel は名前付きの Integer
  や Float の定数を実行時のグローバル変数として出力し、読むたびにロードし、それとの比較も畳まれません
- ゼロへ減衰する状態は `Dsp.flush_tiny` を通し、デノーマルに沈まずゼロに落ちるようにする
- Spinel が型を決めきれず演算をボックス化する場合は、"spms1/sig" の型シードで直す
  (やり方は "spms1/sig/spms1_dsp.rbs" にあります)

ブランチレスは目指すものであって、最後の 1 命令まで徹底する決まりではありません。結果はコンパイラ
などに依存し、まれな分岐や軽い分岐はそのままにしています (リミッターのホールドのブロックの終わり、
25 ms に 1 回など)。そのため、バッファの実行時間は値によって多少ぶれ、最悪実行時間も "sim_load" の
測定値を多少上回ることがあります。バッファの時間に残している余裕は、そのためのものです。


## 処理負荷の見積もり

"sim_load" は、Raspberry Pi Pico 2 の実機なしで、シンセが各オーディオバッファの時間をどれだけ使うかを見積もります。
`sh sim_load/estimate.sh [--profile]` で、GitHub Actions のワークフローと同じく arduino-cli でスケッチをビルドし、
そのシンセ (`Spms1.process_buffer`) を Cortex-M33 のエミュレータ (Unicorn) で動かして、`start_debug_measure` から
`stop_debug_measure` まで (実機の Debug Print が測る区間) の命令数を数えます。デフォルトのパッチで、ノートを
押したままの状態です。

- バッファあたりの命令数 (ビルドしたコードについて正確な値) と、150 MHz (`--mhz F` で変更可) でのサイクル数と時間を表示し、
  48 kHz で 64 サンプルのバッファ 1 つぶんの 1333 us と比べます。サイクル数と時間は 1 次の近似モデルによる
  見積もりです ("sim_load/spms1_load_estimate.py" の `cost` を参照)
- `--program-load` で、プログラム・チェンジの `load_program_patch` (上記) も 1 回数えます (バッファの後)
- `--profile` でサイクルの行き先の関数を、`--modules` でモジュールごとの負荷 (下記。ELF のデバッグ情報と
  実行から求めます) を、`--lines N` で最も重いソース行 N 行を表示します。行は Spinel の `#line` が示す .rb の行で、
  ランタイムのヘッダーの行 (配列アクセスやバスの読み出し) にはインライン展開された先の .rb の行も添えます。`--elf FILE` で別にビルドした ELF (別のコミットのものなど) を見積もれるので、
  2 つの版を比べられます。そのほかは `--help` を参照してください
- `--patch FILE` と `--score FILE` は sim_render と同じものを再生します。パッチ (16 進の MIDI バイト) は最初の
  バッファの前に、スコア (秒単位の時刻と MIDI) はその時刻を含むバッファの前に、スケッチの MIDI ハンドラが書く
  テーブルへ書き込みます。`--per-buffer` でバッファごとの値を表示します。バッファ数を増やす (`--buffers 60`) と、
  値によってバッファの処理時間がどれだけ動くかが分かります。"sim_load/scenarios" のファイルは、Mixer 2 を上限に
  張り付かせる、リミッタを切る、変調を最大にする、フィルタを自己発振させる、ディレイを最短にする、10 ms ごとに
  ノートを弾いてグライドとベンドを掛ける (`--gate 0`) 状況です。v0.6.1 での測定では、
  60 バッファでいずれも 192008〜192826 サイクル (1250〜1255 us) に収まります。デフォルトのパッチは 192113〜192750
  (保持する音を 36、69、96 にしても 192008〜192750) です。差は 0.5% ほどまでで、値で分岐する処理はありません
  (リミッタなしは、リミッタありとサイクル数がまったく同じです)。バッファごとに動くのはオシレータの位相の折り返しだけです
  (「モジュールの書き方」を参照)
- `--check sim_load/reference_i2s.txt --buffers 20 --skip 6` は、オーディオ出力も含めて core 1 全体を動かし、実機で確認した I2S 版と
  比べます。出力のリングに書いた値とレジスターへの書き込みが同じで、負荷の増加が 20 us 以内なら OK です。GitHub Actions が
  スケッチと "pico_sdk" で実行します。core 0 (USB、UART) と、PIO、DMA は動かしません
    - 意図した変更で失敗したときは、表示された違いを見て、実機で確認します。そのうえで `--check` を `--update` に替えて実行し、
      ファイルを変更と同じコミットに入れます
- Python 3 と `pip install unicorn capstone pyelftools numpy` が必要です。各自でインストールするもので、ここには
  含めていません。Unicorn は Python バインディングが BSD ライセンス、エミュレータ本体が GPLv2、Capstone と
  NumPy は BSD ライセンス、pyelftools はパブリックドメインです

最新の版の見積もりです。リリースのたびに置き換えます (前の版のものはこのファイルの履歴にあります。デフォルトの
パッチ、150 MHz、1333 us に対して)。モジュールの設計どおり、ノートを押していてもいなくても、バッファの処理時間は
ほぼ同じです:

| 版 | ノートあり (平均 / 最大) | ノートなし (平均 / 最大) |
| :-- | --: | --: |
| v0.18.0 | 194017 / 194342 サイクル、1293 us (97%) | 193847 / 194042 サイクル、1292 us (97%) |

プログラム・チェンジでのプログラムの読み込み (`--program-load`、無音の間に 1 回、バッファの計測範囲の外): v0.18.0
で 5784 命令、9255 サイクル、62 us です。

見積もりは実機の Debug Print より 10% ほど大きめなので、ここの表の値は実機でバッファにかかる時間そのものではありません。
持ち時間を超えているかは実機の `underruns` で分かります (次の表ではすべて 0):

| 版 | 見積もり (平均) | 実機、I2S (min / max) | 実機、PWM Audio (min / max) | I2S の max / 1333 us |
| :-- | --: | --: | --: | --: |
| v0.18.0、150 MHz (v0.17.0 も。その下の行は 153.6 MHz) | 1293 us | - | 1155 / 1162 us | 87% (PWM Audio) |
| v0.17.0 | 1295 us | 1155 / 1161 us | - | 87% |
| v0.16.0 | 1358 us | - | - | - |
| v0.15.0, v0.15.1 | 1358 us | 1232 / 1238 us | - | 93% |
| v0.14.0 | 1317 us | - / 1188 us | - / 1197 us | 89% |
| v0.13.0 (494e0f1, 途中の版) | 1317 us | 1192 / 1196 us | - | 90% |
| v0.12.0 (f1d96c6, 途中の版) | 1316 us | 1185 / 1190 us | - | 89% |
| v0.12.0 の途中の版 (フィルター係数をすべて毎サンプル計算) | 1388 us | 1244 / 1248 us | 1241 / 1247 us | 94% |
| v0.11.0 | 1270 us | 1133 / 1136 us | - | 85% |
| v0.9.0, v0.10.0 | 1248 us | 1121 / 1124 us | 1122 / 1127 us | 84% |
| v0.7.0 | 1290 us | 1149 / 1153 us | - | 86% |
| v0.6.1, v0.7.1, v0.7.2 | 1250 us | 1119 / 1122 us | - | 84% |
| v0.5.0 | 1240 us | 1108 / 1112 us | - | 83% |

負荷は実機で 90% ほど (1333 us のうち 1200 us) に抑えます。実機でときどき加わる処理 (コア 0、割り込み、出力への
書き込み) の分の余裕を残すためです。実機は見積もりより 10% ほど小さいので、見積もりではおよそ 100% (1333 us) に
あたり、負荷を増やす変更はこれを目安に確かめます。v0.18.0 はこれに収まり、
実機での余裕は約 170 us (13%) です (v0.16.0 は少し超えていました)。

`max` は 1333 us まで使えるわけではありません。バッファごとに core 1 が行う、出力への書き込みを含まないためです。

| | I2S | PWM Audio (GP28 と GP27) |
| :-- | --: | --: |
| `max` に含まれない時間、バッファ 1 つ (見積もり) | 約 35 us | 約 95 us |
| `max` の上限 | 約 1300 us | 約 1240 us |
| **`max` の目標** | **1200 us 以下** | **1200 us 以下** |

目標を超えたら、何で負荷が増えたかを調べます。上限を超えた状態が続くと、出力のサンプルが足りなくなり、`underruns` が増えます。

`--modules` による各モジュールの負荷です (同じ版、ノートあり)。「単体」は
そのモジュールのメソッド (process、出力、smooth_parameters) のサイクル、「共通込み」はそれに共通部分の分担
(入力の信号バスからの読み出し、出力の書き込み、実行順の振り分けの均等割り) を足したものです。残りの共通部分は、
サンプルのループ、出力、MIDI、CC です:

| モジュール | 単体 | 共通込み |
| :-- | --: | --: |
| Filter 1 | 11.0% (147 us) | 12.9% (172 us) |
| Filter 2 | 11.0% (147 us) | 12.9% (172 us) |
| Delay 1 | 5.7% (76 us) | 12.1% (161 us) |
| Osc 2 (Sync あり) | 9.4% (125 us) | 11.0% (146 us) |
| Amp 1 (Distortion あり) | 7.7% (103 us) | 8.9% (119 us) |
| Osc 1 | 6.1% (81 us) | 7.6% (101 us) |
| Chorus 1 | 6.5% (87 us) | 7.4% (99 us) |
| LFO 1 | 4.3% (58 us) | 5.6% (75 us) |
| Pitch 1 | 2.4% (32 us) | 3.6% (48 us) |
| Mixer 1 | 1.6% (22 us) | 2.9% (38 us) |
| Mixer 2 | 1.6% (22 us) | 2.9% (38 us) |
| Noise 1 | 2.0% (27 us) | 2.8% (38 us) |
| EG 1 | 2.0% (27 us) | 2.7% (37 us) |
| EG 2 | 2.0% (26 us) | 2.7% (35 us) |
| 残りの共通部分 | | 1.0% (14 us) |

(サンプルのループなど、v0.17.0 より前は「残りの共通部分」に入っていた約 60 us が、Delay 1 の共通込みに数えられています。
合計は正しいのですが、分け方は正確ではありません。)


## エイリアシングの測定

"sim_aliasing" は、sim_render でシンセのエイリアシング (折り返し) を測り、最新の測定を
[sim_aliasing/README.md](sim_aliasing/README.md) に残します (英語)。`sh sim_aliasing/spms1_aliasing.sh [--no-spinel] [ディレクトリ]` で、
CC で音を一定にしたデフォルトのパッチを、ノコギリ波、パルス波、サイン波 (Osc 1 のサブ) で単音で鳴らし、
Cutoff、Filter 2 Resonance、Drive、Mode、Amp Distortion のいくつかの値で、出力の倍音以外の成分を、全体に対する比と
絶対値で表にします。別の版の "spms1_type2" (タグの worktree) を渡すと、そちらも測って比べます。

- まとめ (v0.13.0): ほとんどのケースでエイリアシングは十分小さいです。5 kHz 以下 (最も聞こえやすい帯域) は -55 dB 以下で、
  フィルター自体はほとんど加えず (サイン波で -78 dB 以下)、強い Drive も v0.10.0 と同じか、より小さいです。
  例外は、ハードリミットを超えるレベル、高い音のシンク、パッチによるオーディオレートのピッチ変調です (下記)
- 大きな値は、オシレーター自身の 12 kHz 以上の折り返し (そこでは PolyBLEP が抑えきれない) が、高い Cutoff、HP、BP で
  そのまま出るものか、出力がとても小さいときの比です (低い Cutoff のずっと上の音: 絶対値では約 -115 dBFS 以下)
- Amp Distortion (ADAA): サイン波は、どの Distortion でも 5 kHz 以下が -87 dB 以下、ノコギリ波は最大 -55 dB (124) です
- オシレーター単体: C8 まで 5 kHz 以下が -65 dB 以下です (シンクは高い音で増え、5 度上の C7 で -58 dB、+19 半音の C8 で -51 dB)。12 kHz 以上は高い音ほど
  増えます (PolyBLEP)。ハードリミット: Filter 1 の出力クリップに 6 dB 超えで入れると 5 kHz 以下が -42〜-51 dB、Mixer 2 の合計が
  1.0 を超えるときは -57 dB 以下です
- 自己発振: 3 倍音の折り返しは -88 dB 以下で、高いカットオフで弱める処理が効いています。パッチによるオーディオレートの変調は、
  カットオフへは v0.12.0 から 5 kHz 以下で -82〜-69 dB です (フィルターが Mod In を毎サンプル読むため。それまでは 4 サンプルごとに読み、
  12 kHz を基準に折り返して -35〜-23 dB)。ピッチへは、指数的な FM なので音程がずれ、倍音になりません


## GitHub Actions

"../.github/workflows/spms1-type2.yml" の "SPMS-1 (type-2) Build (UF2 and Web)" を手動で実行します
(リリース時など、Actions タブの "Run workflow" で)。毎回、以下をすべて行います:

- UF2: "spms1/spms1.ino" を Arduino-Pico 6.5.0 で PWM Audio 版と I2S 版にコンパイルし、UF2 ファイルを
  成果物 (artifact) として残します
- SPMS-1 Web: "spms1_web_synth.js" をビルド・テストし、成果物として残します
- シミュレーター: "sim_spinel" と "sim_render" を Linux、macOS、Windows でビルドしてレンダリングし、
  Linux では CRuby とのレンダリングの比較もします (デフォルトのパッチ、例のスコア (例のパッチあり・なし)、プログラムの
  スコア "sim_render/examples/score_programs_example.txt": Save と、それを呼び出すプログラム・チェンジ、保存のない
  プログラムへのもの、連続したもの、クリアしたプログラムへのもの、ファクトリー・プログラムへのもの)。Linux では最初に、"spms1_patch.yaml" から生成される
  ファイルが最新か ("patch_gen/spms1_patch_gen.rb --check")、フレーズのバイトコードが "spms1_phrase.rb" と gem のクラスを
  mrbc (mruby 4.1.1、ビルドしてキャッシュ) で変換したものと同じか ("spms1/script_gen.sh")、"mrubyc_mcu/mark_ram.rb" で
  付け足す印がないかを確認します。また、ランタイムの関数と変数がどこで宣言されても
  同じ型かも確認します ("spinel_mcu/lto_type_check.sh")。片側で float、もう片側で double と宣言された関数は、
  ほかでは気づけません (MCU 向けに `sp_float` でランタイムを float にしているため、起こりやすい誤りです)
- Spinel: README が指定するリリース (Spinel の "Release:") をビルドし、"spms1_main.c" が .rb ファイルから作られるものと一致するかを確認します。
  また、ランタイムのファイルがそのリリースに "spinel_mcu/spinel_mcu.patch" を当てたものかを確認します (下記参照)
- "commit_package" を選び、上記がすべて通ると、UF2 ファイル ("bin") と "spms1_web_synth.js" を選んだブランチに
  コミットします (ビルドの後でソースが変わっていた場合と、何も変わっていない場合はコミットしません)


## リリース

基本的に、次の順で行います (日付は JST):

1. 実機で確認します (PWM Audio 版と I2S 版)
2. その版の主な変更を "CHANGELOG.md" に新しい順にまとめ、シンセを使う人に向けて整理します。大事なものから順に、コミットがいくつあっても
   1 つの変更は 1 項目にし、細かいことはドキュメントに任せ、開発者向けのことは最後に置きます。各項目がその版の実際の動きと合っているかを確かめ、
   ドキュメント ("README.md"、"README.ja.md"、"spms1_development.md" とその日本語版) にも、追加、変更、削除したことが書かれているかを確かめます
3. バージョンを変えます: "README.md" と "README.ja.md" の 1 行目、エディタの `<span class="version">`、
   "spms1_midi_chart.md" の Version と Date (MIDI の仕様が変わらなくても毎回)
4. 負荷を見積もり (`sh sim_load/estimate.sh`、ノートありと `--gate 0`、`--modules`)、「処理負荷の見積もり」の表を置き換えます。
   オシレーター、フィルター、アンプのディストーションの音が変わったときは、エイリアシングも測り
   (前のリリースの worktree を付けて `sh sim_aliasing/spms1_aliasing.sh`)、"sim_aliasing/README.md" の表 (と結果) を置き換えます
   デフォルトのパッチか番号付けが変わったときは、"patches/Bass_Lead-spms1_type2.json" (Recall Factory の #8) と "patches/Initial-spms1_type2.json" (Init) をエディタから保存し直し、"patches/Factory_Presets-spms1_type2.json" のプリセットもファクトリー・プログラム (#8 から) に合わせます
   (Init のあと Patch パネルの Save)
5. "type-2: Version X.Y.Z" としてコミットします
6. develop でワークフロー (上記) を "commit_package" 付きで実行し、UF2 ファイルと SPMS-1 Web を更新します
7. プルリクエスト "type-2 vX.Y.Z" で develop を main にマージします
8. main の "spms1_type2" フォルダをアーカイブ "SPMS-1-type-2-vX.Y.Z.zip" にします (リポジトリにあるファイルだけで、
   UF2 ファイル、エディタ、SPMS-1 Web を含みます):
   `git fetch origin && git archive --format=zip -o SPMS-1-type-2-vX.Y.Z.zip origin/main spms1_type2`
9. GitHub でリリースを公開します (Releases の "Draft a new release"): タグ "type-2-vX.Y.Z" を main (そのマージコミット)
   に公開時に作り、タイトルは "SPMS-1 (type-2) vX.Y.Z"、本文は "CHANGELOG.md" ("#9" は "#&#8203;9" と書く。そのままでは Issue へのリンクになる) のその版の変更と、アーカイブの中身
   ("bin" の UF2 ファイル、"spms1_editor.html"、"README.md") の数行で、アーカイブを添付します。SPMS-1 は type ごとに
   バージョンが別なので、タグに type を入れます (`git tag -l 'type-2-*'` で type-2 のものが一覧できます)。ほかの type の
   リリースでは、"Set as the latest release" を最新として見せたい type のものにします

- 管理者向け: リリース後、公式ページ ([risgk.github.io](https://github.com/risgk/risgk.github.io)) の SPMS-1 (type-2) Editor と
  SPMS-1 (type-2) Web を更新します。main の "spms1_editor.html"、"spms1_web_synth.js"、"spms1_web_script.js" をそこの "midi-synthesizer-spms-1/spms1_type2"
  にコピーし、開発版 "spms1_editor_dev.html" ("spms1_web_synth.js" と "spms1_web_script.js" を "spms1_web_synth_dev.js" と
  "spms1_web_script_dev.js" に替えたもの) と、その 2 つのファイルも更新します (フォークでは不要です)。そのあと
  `node web/spms1_web_stamp.js <そこのエディタ>` で、それぞれのエディタが読むファイルに印を付けます


## Ruby と違うところ

シンセは CRuby も含め Ruby のとおりに動きます ("sim_cruby" 参照)。ただし MCU では賄えない次の点は別です。
どれも 1 か所で行い、そこに理由を書いてあります。これ以外の Spinel やそのランタイムへの変更は、
プログラムの動きを変えません:

- Float は double でなく 32 ビットの float です。RP2350 の FPU は単精度だけなので。"sp_types.h" の
  `SP_USE_FLOAT32` (Spinel のスイッチ。"spinel_mcu/spinel_mcu.patch" でここでは 1) が決めます。
  結果は CRuby とは精度のぶん違い、sim_cruby の比較はそれを見込んでいます。これがないと、Float の
  演算はすべてソフトウェアになります
- Integer の `+ - *` は Bignum に広がらず、ポインタ幅 (RP2350 では 32 ビット) で桁あふれのまま回ります。
  `spinel --int-overflow=wrap` と同じです ("spinel_rt_mcu_head.h" の `SP_INT_OVERFLOW_MODE_WRAP`)。シンセの
  整数は 32 ビットに遠く届かない添字やカウンタです。これがないと、検査が毎サンプルのコードの命令の
  約 8% になります
- OS が要るものは、OS のないシステムと同じく失敗します: Spinel の newlib ポート (下記) が、ボードにない
  呼び出し (ファイル、プロセス、ソケットなど) に ENOSYS を返すので、`File.open` は `Errno::ENOSYS` を
  出します。ランタイムはシグナルなしでビルドされます。表は SRAM に合わせてあり、GC ルートが 256 を超えると
  残りはヒープに置かれます。シンセが鳴っている間は何もヒープから確保してはいけないので、sim_render は
  それを報告します ("sp_gc.h" 参照)


## Spinel の更新

"spms1" のランタイムのファイルは、README が指定するリリースの Spinel の `lib` (と `lib/regexp`) のすべてと、
実機向けの Spinel の newlib ポート (下記) を、Arduino のビルドが受け付ける形にしたものです
(`spinel_mcu/update.sh` が書き出します。そちらを参照)。MCU 向けの変更は 2 か所にまとめてあります:

- "spinel_rt_mcu_head.h"、"spinel_rt_mcu_cold.h": MCU 向けに足すもの --
  シンセ本体のセクションと pragma、オーバーフロー検査なしの Integer 演算 (`SP_INT_OVERFLOW_MODE_WRAP`。
  `spinel --int-overflow=wrap` と同じ)、そして "spinel_rt.h" の最後で生成コードを
  ランタイムにつなぐものとスケッチの "spms1_bus.h"、"spms1_dsp.h"、"spms1_midi_read.h"、"spms1_parameters.h"。"spinel_rt.h" にはそれぞれの `#include` 行だけがあります
- "spinel_mcu/spinel_mcu.patch": Spinel 自身のファイルへの変更 -- "sp_types.h" で、newlib ポートの設定
  ("spnl/newlib/sp_newlib_config.h"。Spinel のビルドでは `-include` で渡すもの) を読み込み、
  `SP_USE_FLOAT32` を 1 にすること。Float#to_i ("sp_alloc.h" の `sp_float_to_i_checked`) の範囲検査をビット列で
  行い、例外を出す呼び出しを戻らないものにすること (結果は同じで、検査がバッファあたり約 76 us から約 21 us に
  なります。そちらを参照)。"sp_array.h" で、型付き Array の遅い読み出し (`*_oget_slow`) を、実際そうであるとおり pure と
  宣言すること (その呼び出しの前後の読み出しが、レジスタに置いた値を読み直さずに済み、バッファあたり約 26 us 軽くなります)。"sp_gc.h" で、配列を超えた
  GC ルートの検査 (sim_render 用)。"sp_newlib.c" を実機 (`ARDUINO`) でだけビルドし、newlib の malloc が
  問い合わせるページサイズを返すこと (そうしないと代わりの `sysconf` が newlib 自身のものに取って代わり、
  確保がすべて失敗します) と、宣言だけあって実体のない newlib (`_POSIX_TIMERS` が 0。Arduino-Pico のもの)
  向けの `clock_gettime`。変更するファイルの隣には、リリースのままのコピー "NAME.orig" があります
- "NAME.inc" ごとの "NAME_inc.h" ("sp_unicase_map.inc" など、ランタイムが読み込む表やコード): 中身は
  同じで、Arduino のビルドがスケッチと一緒にコピーする名前にしたもの (.inc ファイルはコピーされないため)。
  `spinel_mcu/update.sh` が書き出し、パッチでランタイムがこちらを読み込むようにしています

RP2350 の FPU は単精度だけなので、Float は float です。ランタイム全体と生成コードを Spinel 自身の
スイッチ `SP_USE_FLOAT32` が決めます: "sp_types.h" でここでは 1 にしていて、0 にすると Spinel の既定の
とおり double になり、結果は CRuby と同じです。Spinel は Float を `sp_float`、リテラルを `SP_FLT(0.5)`、
Float と Math の定数を `SP_FLT_EPSILON` や `SP_FLT_PI` などと書き、スイッチがあるとそれらは float
(`0.5f`、`FLT_EPSILON`) になり、"sp_float32_math.h" が数学関数の float 版 (`sinf`) を呼ぶので、
`#define double float` も `single-precision-constant` も要りません。精度以外に float で変わる点は
Spinel の "docs/float32.md" にあります。`Float#to_s` は、同じ float に読み戻せる最短の桁を出します
(`0.1`、`0.33333334`)。

シンセの下に OS はありません。C ライブラリは newlib で、Spinel 自身の newlib ポート (`lib/newlib`。Spinel の
"docs/newlib.md" 参照) が、newlib にない POSIX の部分を補います: ヘッダーは "spnl/newlib" にあり
(ランタイムは "spnl/NAME.h" を通して読みます。`ARDUINO` が定義される実機ではポートのもの、シミュレーター
ではコンピューター自身のもの)、ボードにない呼び出しの代わりは "sp_newlib.c" にあって ENOSYS で失敗します。
そのため、ランタイムはすべてそのままビルドし、シンセが使わないものはリンカが捨てます。
シミュレーターと SPMS-1 Web は同じランタイムをコンピューターの C ライブラリでビルドし、Windows では
Spinel の Windows ポート (`lib/win32`。Spinel の "docs/windows.md" 参照) も使います。update.sh が
リリースのまま "sim_spinel/win32" にコピーします。

新しいリリースは GitHub Actions で取り込むので、特定の OS は要りません:

1. "SPMS-1 (type-2) Try a Spinel Release" ("../.github/workflows/spms1-type2-spinel-try.yml") を、
   ブランチを選び、リリースのタグを指定して手動で実行します。`sh spinel_mcu/update.sh update TAG` で
   リリースを取り込み (ファイルをコピーし、パッチを当て、README.ja.md と README.md のリリース名を
   書き換えます)、"spms1_main.c" を再生成し、ランタイムの型が食い違っていないかを確かめ
   ("spinel_mcu/lto_type_check.sh"、"GitHub Actions" 参照)、CRuby とレンダリングを比べ (リリースのせいでシンセが
   鳴っている間に確保したり、GC ルートが収まらなくなったりすると失敗します)、取り込む前と後の
   UF2 をビルドします (`sp_float` が `float` でなくなるとビルドが止まります)。何もコミットせず、
   変わったものを成果物 (artifact) として残します
2. 実行結果のまとめを見ます。"spinel_mcu/size_report.sh" が 2 つのビルドを比べ、RAM 上のシンセ本体
   (`sp_Spms1_s_process_buffer`)、RAM、flash がどれだけ増えたかを表示し、2% を超えると警告します。本体が大きく
   なると 1 サンプルあたりの命令が増えますが、音にもシミュレーターにも表れません。リリースが
   `lib` に足したファイル (それらが読み込む .inc ファイルも) もここに出ます (ほかと同じくコピーされます)。
   newlib ポートはそれらを実機でビルドできるようにするためのもので、ポートが補わないものが要るファイルは
   UF2 のビルドで失敗します
3. 成果物の "spinel-TAG.diff" をリポジトリの最上位で当て (`git apply spinel-TAG.diff`)、
   コミットして、ビルド用のワークフローを実行します。その Spinel ジョブが結果を確認します
   (`sh sim_load/estimate.sh` が `from the flash: nothing` と表示することも確かめます。「実行時の構成」参照)
   (`sh spinel_mcu/update.sh check`)
4. 当たらなかった hunk は成果物の "NAME.rej" に入り、実行は失敗します。それ以外はすべて diff に
   入っています。diff を当てた後で手で変更し、`sh spinel_mcu/update.sh save` でパッチを書き直します
   (diff だけで動きます。Windows では Git Bash にあります)。そのうえで、ブランチで手順 1 を
   もう一度実行します
   - newlib ポートが補わないものは、実機のビルドでだけわかります: シミュレーターはランタイムを
     コンピューターの C ライブラリでビルドします

手動実行のワークフローは GitHub がデフォルトブランチのものを使うので、デフォルトブランチに
入ってから実行できます。実行するブランチはそのとき選べます。

ランタイムのファイルをさらに変更するときは、"NAME.orig" がなければ先にコピーしてから編集し、
`sh spinel_mcu/update.sh save` を実行します。

スクリプトはこのフォルダからローカルでも実行できます: `sh spinel_mcu/update.sh update TAG`、
`sh spinel_mcu/update.sh check` (どちらも `--spinel DIR` で、clone せずにチェックアウト済みの
Spinel を使います)、`sh spinel_mcu/size_report.sh BEFORE.elf AFTER.elf` (`arduino-cli compile
--output-dir DIR` が DIR に残す .elf)。git、diff、GNU patch が必要で、size_report.sh には
Arduino-Pico コアのツールが必要です。動作を確認しているのは Linux だけです。Windows では Git Bash に
すべてあり、macOS では `brew install gpatch` で GNU patch が入ります。


## 生成コードの確認

サンプル単位の処理に手を入れたら、書き込む前にコンパイラが何を生成したか見る価値があります。
Ruby でブランチレスに書いても、バイナリがブランチレスになるとは限りません。決めるのは GCC で、
その判断は関数全体に依存します。スケッチのフォルダ "spms1" で、
Spinel の出力を単体でコンパイルします。

```
arm-none-eabi-gcc -c -g -mcpu=cortex-m33 -mthumb -march=armv8-m.main+fp+dsp -mfloat-abi=softfp -mcmse -std=gnu23 -Os -DARDUINO -I. -o out.o spms1_main.c
```

コンパイラは Arduino-Pico コアに同梱されており、`packages/rp2040/tools/pqt-gcc` の下にあります。
`-DARDUINO` で、Arduino のビルドと同じく Spinel の newlib ポートのヘッダー ("spnl") を読みます。
あとは `arm-none-eabi-objdump -d out.o` で `sp_Spms1_s_process_buffer` の中の条件分岐を数え、
`arm-none-eabi-objdump --dwarf=decodedline out.o` でアドレスを元の Ruby の行に戻せます。生成された
C が `.rb` を指す `#line` を持っているので、対応は最後まで残ります。

読む前に知っておくべきことが 4 つあります。

- 上の `-Os` は実際の設定ではありません。"spinel_rt_mcu_head.h" が `#pragma GCC optimize ("O3")` を
  持っており、この翻訳単位ではコマンドラインの指定を上書きします。`-O3` を渡しても `-Os` を
  渡しても結果は変わりません
- シンセ本体は `.text` にありません。"spinel_rt_mcu_cold.h" の宣言が `.time_critical` に
  置きます。2 つのビルドが同じコードだと示すには、それぞれに
  `arm-none-eabi-objcopy -O binary --only-section=.time_critical` をかけてバイト比較します。
  コメントだけの変更は "spms1_main.c" の `#line` を全部動かして他は何も変えませんが、その確認も
  この方法です
- 単体コンパイルは実際のファームウェアより 200 命令ほど短く出ます。本番のビルドでは `flatten` が
  スケッチ側の関数までシンセ本体に取り込むからです。単体ビルド同士の差分は信用できますが、
  絶対値は信用できません。絶対値は Arduino のビルドキャッシュに残る `.elf` から取ります
- テスト用の小さな関数でうまくコンパイルされる書き方が、約 9000 命令のシンセ本体に
  インライン展開されたあとも同じとは限りません。小さなファイルではなく、実物で測ります
