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
      `midi max` は、前回の表示から core 0 の Ruby のハンドラ (「Ruby の MIDI ハンドラ」を参照) が MIDI メッセージ 1 つに
      かけた最長の時間 (us)、`failed` はその VM が動いていれば 0 です (止まると 1-4 になり、MIDI は処理されません)
    - `underruns`: 起動から出力の DMA がシンセを追い越した回数。音が鳴っていればそのたびにクリックが
      聞こえます。0 のままであるべきです。出力への書き込みは `min` と `max` が測る範囲の後にあり (PWM Audio で
      1 バッファ約 40 us、I2S ではそれより少ない)、バッファが持ち時間を超えたことはまずここに現れます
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
- core 0 は MIDI を読み、1 ms 休みます (`delay(1)`)。1 回に USB MIDI を 4 バイト、UART MIDI を 8 バイト読み、
  31250 bps で届く約 3.2 バイトを上回ります。メッセージは次のバッファで反映されます。各メッセージは mruby/c 上の
  Ruby で処理し (「Ruby の MIDI ハンドラ」を参照)、終わってから次を読みます
- Mute (NRPN 117/0) は出力を 4 ms でフェードアウト・インし、少なくとも 9 バッファ無音を保ちます。コーラスと
  リミッターの先読みはこの間に流れ切ります。モジュールは動き続けます
- Save (NRPN 117/2) は出力が無音になってから core 1 が書き込みます。リングバッファ全体を無音で埋め、フラッシュの
  そのプログラムのセクターを、違いがあれば消去して書き込みます。その間 (約 50-100 ms) は core 0 も止まります。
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
("spms1_main.rb" が読むテーブルと、それを埋めるハンドラ) で MIDI を扱うので、そこを変えれば実機とすべての
ホストに一度に反映されます。sim_spinel と sim_render はスケッチと同じく Ruby のハンドラを mruby/c で動かし、
SPMS-1 Web は同じハンドラをシンセと一緒に Spinel でコンパイルして動かします (「Ruby の MIDI ハンドラ」を参照)。シグナルバスと実行順もスケッチの "spms1_bus.h" のものを、CC の値と NRPN のテーブルの読み出しも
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


## Ruby の MIDI ハンドラ

MIDI は Ruby で処理します。"spms1/spms1_control.rb" を、実機では core 0 の mruby/c で動かし (core 1 は他の .rb
ファイルから Spinel が作ったシンセを動かします)、SPMS-1 Web ではシンセと一緒に Spinel でコンパイルします。ハンドラは、
シンセが読む "spms1_midi_state.h" のテーブルを、そこにある C のハンドラと同じように埋めます。対象は、ノート (1 音の
レガートを含む)、CC (NRPN と Channel Mode を含む)、システムのエントリ、プログラム・チェンジ、ピッチベンド、NRPN の値と
名前の SysEx です。テーブルと、パッチ全体の処理 (Reset、Save、Load、フラッシュ) は C に残し、ハンドラはモジュール
`Host` から呼びます。そのメソッドは "spms1_midi_state.h" にある同じ名前の C の関数です。

- ファイルと、それを動かすもの:

  | ファイル | mruby/c (core 0。sim_spinel、sim_render) | Spinel (シンセ。SPMS-1 Web) |
  |---|---|---|
  | "spms1_control.rb": ハンドラと、`Host.receive_midi_message` が -1 を返すまでメッセージを受け取る `midi_receive` | 使う | 使う ("spms1_main.rb" が require) |
  | "spms1_control_loop.rb": `while true; midi_receive; end` | 使う | 使わない |
  | `Host` | C で定義 ("spms1_control.c") | "spms1_control_host.rb" で宣言 (`ffi_func`) |
  | メッセージの来かた | 1 つごとに VM を再開し、なくなると `Host.receive_midi_message` で VM が止まる。呼び出しが戻る前に、呼んだコアで処理 | シンセが各バッファの最初に `midi_receive` を呼ぶ。キュー (`SPMS1_CONTROL_QUEUE`) に溜めたバイトを、そこで 1 メッセージずつパース |

- 実機と sim_spinel、sim_render では、シンセからの呼び出しはメッセージを受け取りません (`receive_midi_message` が
  -1 を返す)。メッセージは従来どおり次のバッファで反映され、core 1 も変わりません (見積もりはどちらも 1358 / 1360 us)。
  SPMS-1 Web は `SPMS1_CONTROL_QUEUE` を定義します。MIDI は、シンセが次のブロックを待っている間、つまり Spinel の
  コードの呼び出しの途中に届き、そこで別の呼び出しはできないので、ハンドラはシンセ自身の呼び出しの中で動かします。
  どちらも定義しないホストは "spms1_midi_state.h" の C のハンドラを動かします。"sim_cruby/spms1_c_midi.rb" はその
  CRuby 向けの写しです。ハンドラを変えるときは "spms1_control.rb" と "spms1_midi_state.h" の両方を変えます
- ハンドラはトップレベルのメソッド (`midi_*`) で、定数もトップレベルです。mruby/c はモジュールのメソッドからの定数を、
  入れ子の名前を毎回文字列で作って探すので、メッセージごとに約 30% 多くかかっていました
- "spms1_control.rb" か "spms1_control_loop.rb" を変えたら `sh spms1/control_gen.sh` を実行します (mruby 4.x の
  mrbc を PATH に置くか `MRBC=...`。置いてあるものは 4.1.1 で作りました)。スケッチが読み込むバイトコード
  "spms1/spms1_control_bytecode.c" を書き出します。ここに置いておくので、スケッチのビルドに mrbc は要りません。
  そのあと、シンセの .rb ファイルを変えたときと同じく "spms1/spms1_main.c" を作り直します
    - mrbc は、Ruby をバイトコードに変換する [mruby](https://github.com/mruby/mruby) のコンパイラです。GitHub Actions の
      ワークフロー (Linux) と同じく、Git、Ruby (rake を含む)、C コンパイラでソースからビルドします:

      ```
      git clone --depth 1 -b 4.1.1 https://github.com/mruby/mruby.git
      cd mruby
      rake
      ```

      そのあと "spms1_type2" で `MRBC=<mruby のフォルダ>/build/host/bin/mrbc sh spms1/control_gen.sh` を実行します
    - macOS では `brew install mruby` に mrbc が入っています (2026 年 12 月時点で 4.1.1)。Windows 向けは、mruby のリリースは
      ソースで、MSYS2 のパッケージは 3.4.0 (2026 年 12 月時点) です。3.4.0 のバイトコードは、ここの mruby/c が読む形式
      (mruby 4.x の RITE0400) より古いものです。ビルドを試したのは Linux だけです
    - Windows では、WSL の中で Linux と同じく mrbc をビルドし (Ubuntu なら先に `sudo apt install git ruby rake build-essential`)、
      `control_gen.sh` も WSL の中で、同じチェックアウトの "spms1_type2" (例: "/mnt/c/" の下) から実行します。Windows 用の mrbc は
      要りません。Spinel も WSL の中のものを使えます (上の "sim_spinel" を参照)
- mruby/c は "spms1/src/mrubyc" に取り込んでいます。どのコミットか、何を変えたか ("vm_config.h" の先頭の設定と
  "hal.h") は、その README にあります。更新したら `ruby mrubyc_mcu/mark_ram.rb` を実行します。ハンドラが通る
  mruby/c の関数に、実機で RAM に置く印 (`MRBC_RAM_FUNC`) を付け直します。シンセと同じ理由です。フラッシュ上では
  core 1 と共有する XIP キャッシュを通るため core 1 の `max` が約 17 us 増え、RAM に置くと約 6 us でした。
  バイトコードも RAM にコピーします
- コスト: RAM が約 40 KB 増えます (VM の 16 KB (使うのは約 9 KB)、バイトコード、RAM に置くコード)。core 0 では
  ノートや CC が約 8,000 命令 (数十 us)、114 個の NRPN の値の SysEx が実機で約 0.75 ms かかります (C では数十 us)。
  core 1 は変わりません (見積もり 1358 / 1360 us。実機で min 1230 us、max 1240 us、C では 1228 / 1234 us)。
  シンセ側のハンドラの写しは実機では動きませんが、フラッシュを約 2 KB 使います
- sim_render の出力と、ランダムなメッセージ 5 万個 (SysEx、Save、Load、名前、プログラム・チェンジを含む) のそれぞれの
  後のテーブルは、C のハンドラ、mruby/c、Spinel のどれでも同じになります。SPMS-1 Web の出力も、ノート、ピッチベンド、
  CC、NRPN、SysEx をランダムに 400 回送って、サンプル単位で同じです


## モジュールの追加

このシンセはフレームワークとして作られていて、音はその上に載るモジュールが作ります。

- "spms1/spms1_framework.rb": どのシンセでも共通の部分。ホストが提供する関数 (`Spms1::C`。
  "spms1.ino" と各シミュレーターが実装します)、MIDI からモジュールが受け取る値への変換、下の決まり事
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
- Python 3 と `pip install unicorn capstone pyelftools numpy` が必要です。各自でインストールするもので、ここには
  含めていません。Unicorn は Python バインディングが BSD ライセンス、エミュレータ本体が GPLv2、Capstone と
  NumPy は BSD ライセンス、pyelftools はパブリックドメインです

最新の版の見積もりです。リリースのたびに置き換えます (前の版のものはこのファイルの履歴にあります。デフォルトの
パッチ、153.6 MHz、1333 us に対して)。モジュールの設計どおり、ノートを押していてもいなくても、バッファの処理時間は
ほぼ同じです:

| 版 | ノートあり (平均 / 最大) | ノートなし (平均 / 最大) |
| :-- | --: | --: |
| v0.16.0 | 208574 / 208884 サイクル、1358 us (102%) | 208417 / 208612 サイクル、1357 us (102%) |

プログラム・チェンジでのプログラムの読み込み (`--program-load`、無音の間に 1 回、バッファの計測範囲の外): v0.16.0
で 5776 命令、9243 サイクル、60 us です。

見積もりは実機の Debug Print より 10% ほど大きめなので、ここの表の値は実機でバッファにかかる時間そのものではありません。
持ち時間を超えているかは実機の `underruns` で分かります (次の表ではすべて 0):

| 版 | 見積もり (平均) | 実機、I2S (min / max) | 実機、PWM Audio (min / max) | I2S の max / 1333 us |
| :-- | --: | --: | --: | --: |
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
あたり、負荷を増やす変更はこれを目安に確かめます。v0.16.0 は Spinel のランタイムとエントリーのぶんでこれを少し超えます。
v0.15.1 と同じ見積もりで、v0.15.1 の実機での余裕は約 95 us (7%) です。

`--modules` による各モジュールの負荷です (同じ版、ノートあり)。「単体」は
そのモジュールのメソッド (process、出力、smooth_parameters) のサイクル、「共通込み」はそれに共通部分の分担
(入力の信号バスからの読み出し、出力の書き込み、実行順の振り分けの均等割り) を足したものです。残りの共通部分は、
サンプルのループ、出力、MIDI、CC です:

| モジュール | 単体 | 共通込み |
| :-- | --: | --: |
| Filter 1 | 11.5% (154 us) | 13.4% (178 us) |
| Filter 2 | 11.5% (154 us) | 13.4% (178 us) |
| Osc 2 (Sync あり) | 9.4% (126 us) | 11.0% (146 us) |
| Amp 1 (Distortion あり) | 8.9% (119 us) | 10.1% (134 us) |
| Osc 1 | 6.2% (82 us) | 7.6% (101 us) |
| Delay 1 | 5.9% (79 us) | 7.3% (98 us) |
| Chorus 1 | 6.3% (84 us) | 7.2% (96 us) |
| LFO 1 | 4.2% (56 us) | 5.4% (73 us) |
| Pitch 1 | 2.2% (29 us) | 3.3% (44 us) |
| Mixer 1 | 1.5% (20 us) | 2.7% (36 us) |
| Mixer 2 | 1.5% (20 us) | 2.7% (36 us) |
| Noise 1 | 1.9% (25 us) | 2.6% (35 us) |
| EG 1 | 1.9% (25 us) | 2.6% (34 us) |
| EG 2 | 1.8% (24 us) | 2.5% (33 us) |
| 残りの共通部分 | | 10.2% (136 us) |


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
  ファイルが最新か ("patch_gen/spms1_patch_gen.rb --check")、MIDI ハンドラのバイトコードが "spms1_control.rb" を
  mrbc (mruby 4.1.1、ビルドしてキャッシュ) で変換したものと同じか ("spms1/control_gen.sh")、"mrubyc_mcu/mark_ram.rb" で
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
2. その版の主な変更を "CHANGELOG.md" にまとめます (新しい順)
3. バージョンを変えます: "README.md" と "README.ja.md" の 1 行目、エディタの `<span class="version">`、
   "spms1_midi_chart.md" の Version と Date (MIDI の仕様が変わらなくても毎回)
4. 負荷を見積もり (`sh sim_load/estimate.sh`、ノートありと `--gate 0`、`--modules`)、「処理負荷の見積もり」の表を置き換えます。
   オシレーター、フィルター、アンプのディストーションの音が変わったときは、エイリアシングも測り
   (前のリリースの worktree を付けて `sh sim_aliasing/spms1_aliasing.sh`)、"sim_aliasing/README.md" の表 (と結果) を置き換えます
   デフォルトのパッチか番号付けが変わったときは、"patches/Bass_Lead-spms1_type2.json" (Recall Factory の #8) と "patches/Initial-spms1_type2.json" (Init) をエディタから保存し直します
   (Init のあと Patch パネルの Save)
5. "type-2: Version X.Y.Z" としてコミットします
6. develop でワークフロー (上記) を "commit_package" 付きで実行し、UF2 ファイルと SPMS-1 Web を更新します
7. プルリクエスト "type-2 vX.Y.Z" で develop を main にマージします
8. main の "spms1_type2" フォルダをアーカイブ "SPMS-1-type-2-vX.Y.Z.zip" にします (リポジトリにあるファイルだけで、
   UF2 ファイル、エディタ、SPMS-1 Web を含みます):
   `git fetch origin && git archive --format=zip -o SPMS-1-type-2-vX.Y.Z.zip origin/main spms1_type2`
9. GitHub でリリースを公開します (Releases の "Draft a new release"): タグ "type-2-vX.Y.Z" を main (そのマージコミット)
   に公開時に作り、タイトルは "SPMS-1 (type-2) vX.Y.Z"、本文は "CHANGELOG.md" のその版の変更と、アーカイブの中身
   ("bin" の UF2 ファイル、"spms1_editor.html"、"README.md") の数行で、アーカイブを添付します。SPMS-1 は type ごとに
   バージョンが別なので、タグに type を入れます (`git tag -l 'type-2-*'` で type-2 のものが一覧できます)。ほかの type の
   リリースでは、"Set as the latest release" を最新として見せたい type のものにします

- 管理者向け: リリース後、公式ページ ([risgk.github.io](https://github.com/risgk/risgk.github.io)) の SPMS-1 (type-2) Editor と
  SPMS-1 (type-2) Web を更新します。main の "spms1_editor.html" と "spms1_web_synth.js" をそこの "midi-synthesizer-spms-1/spms1_type2"
  にコピーし、開発版 "spms1_editor_dev.html" ("spms1_web_synth.js" を "spms1_web_synth_dev.js" に替えたもの) と
  "spms1_web_synth_dev.js" も更新します (フォークでは不要です)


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
