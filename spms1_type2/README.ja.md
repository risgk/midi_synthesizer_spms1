MIDI Synthesizer SPMS-1 (type-2) v0.18.0
========================================

- Spinel (Ruby AOT コンパイラ) で作った MIDI シンセサイザー
- 開発: ISGK Instruments (Ryo Ishigaki)
- <https://github.com/risgk/midi_synthesizer_spms1/tree/main/spms1_type2>
- [English README](./README.md) (英語版が正です)
- [変更履歴 (Changelog)](./CHANGELOG.md) (英語)


特徴
----

- Raspberry Pi Pico 2 用の、MIDI で操作するモノフォニック・セミモジュラー・シンセサイザー
- 音源モジュールとして MIDI で制御します
- 後着優先で 1 ノート分を記憶: 前のノートを押さえたまま新しいノートを離すと、前のノートにレガートで戻ります (トリルなどに)
- 48 kHz オーディオ出力: I2S DAC による 24 bit、または PWM Audio (DAC 不要)
- オシレータ: ノコギリ波からパルス波へのモーフ、パルス幅付き (CC#47)。パルス幅のモジュレーション付き (PWM。ピッチ用とは別の 2 つの入力で、デフォルトではどちらの組もエンベロープと LFO。CC#8 と 103)。ノコギリ波、パルス波の個別出力付き。Osc 1 は 1 オクターブ下のサイン波のサブ出力も
- ハードシンク: Sync In (デフォルトで Osc 1 のノコギリ波) が 0 を上へ横切ったところで、Osc 2 がサンプルの間のその位置からやり直します。やり直しの段差も、周期の始まりと同じく PolyBLEP で丸めます (Sync Sw、CC#112)
- エンベロープ: ADS エンベロープ 2 つ。EG 2 はアンプの Mod 2 In 用で、起動時はオルガン型。CC#52、53、54。リリースのスイッチは 2 つとも CC#105
- LFO: 三角波 (PolyBLAMP) と矩形波 (PolyBLEP) の個別出力と、その間をクロスフェードするメイン出力 (Wave、CC#33)。ユニポーラの矩形波は Out Square Unipolar と Out Square Unipolar Inv。リセット入力付き (デフォルトで Note Gate。Reset Sw、CC#113 をオンにするとノートごとにやり直す)。サンプル＆ホールド (S&H In、デフォルトで Noise 1 White を周期の頭とリセットで保持し、Out S&H に出す)
- フィルタ: 2 つの ZDF/TPT ステート・バリアブル・フィルタ (BP 積分器の非線形リーク付き、1 ステップ・ニュートン法で解く)。それぞれ LP、BR、HP、BP の 4 出力と、それらを LP → BR → HP → BP → LP と混ぜるメイン出力 (Mode、CC#39)、ゲイン付きの 2 つのオーディオ入力を持つ。デフォルトでは同じ CC で直列につながり、4 次 (24 dB/oct) のローパスになる。1 つ目のレゾナンスは別 (CC なし)
- アンプ: 2 つのオーディオ入力と、それぞれ最大 +12 dB のゲイン (CC#15)。先読み型のリミッターで、ピークを 1.0 のクランプの手前に、切らずに丸めて収める (Limiter Sw、CC なし、起動時オン)。その手前に、ADAA 付きの左右非対称のソフトクリップへ ×1〜×32 で入れ、ドライブに合わせたトーンを通すディストーション (CC#95)
- コーラス: モノラル入力・ステレオ出力、実行順に入るモジュール
- ディレイ: ステレオ、フィードバック付き、実行順に入るモジュール (最大 340 ms)
- ピッチ: ノートのピッチを扱う、実行順に入るモジュール。指数カーブのラグによるポルタメント (CC#5)、その後に足すピッチベンド、鍵盤のストレッチ (ベンドレンジは CC#57、ストレッチは CC#22)
- ステレオ出力: コーラスがモノラルの音を左右に広げ、ディレイが左右を分けたまま運びます
- Ruby のスクリプト: シンセを演奏したり、シンセに届く MIDI を途中で受け取ったりできます。ブラウザでも実機でも動き、ピンにつないだつまみ、ボタン、LED も使えます ([スクリプト](./spms1_scripting.ja.md) を参照)


必要なハードウェア
------------------

- Raspberry Pi Pico 2 (RP2350)
    - [Raspberry Pi Pico 2](https://www.raspberrypi.com/products/raspberry-pi-pico-2/)
    - I2S DAC ハードウェア (48 kHz/24 bit、スケッチのデフォルト)
        - Pimoroni [Pico Audio Pack](https://shop.pimoroni.com/products/pico-audio-pack) (PIM544)
        - [Adafruit PCM5102 I2S DAC](https://www.adafruit.com/product/6250) (Product ID: 6250)
        - GY-PCM5102 (PCM5102A I2S DAC モジュール)
    - または PWM Audio 出力 (DAC 不要): "spms1_synth.h" の `SPMS1_USE_PWM_AUDIO_INSTEAD_OF_I2S` のコメントを外してください
        - または、実機に送ったスクリプトで、出力とピンを選べます ([スクリプト](./spms1_scripting.ja.md) を参照)
        - L は GP28、R は GP27 で、Pimoroni [Pico VGA Demo Base](https://shop.pimoroni.com/products/pimoroni-pico-vga-demo-base) (PIM553) と同じです
        - ピンはアンプかアクティブスピーカーのライン入力につないでください。ピンにヘッドホンやパッシブスピーカーはつながないで
          ください: 大きな電流が流れ、Pico や機器を傷めることがあります
            - Pico VGA Demo Base のオーディオジャックは、[Hardware design with RP2040](https://datasheets.raspberrypi.com/rp2040/hardware-design-with-rp2040.pdf)
              の「PWM audio」の回路 (バッファ、アナログフィルタ、AC カップリング) の後にあり、アンプかヘッドホンにつなげます
        - PWM のリップルを取り除くため、各出力に RC ローパスフィルタを付けることをお勧めします
            - 矩形波が流れるケーブルからの輻射ノイズ (EMI) も減らせます。ケーブルの先ではなく、ピンの近くに付けてください
        - RC フィルタを付けない場合は、抵抗か接続先の機器の入力ゲイン (ボリューム) でレベルを下げてください:
          PWM のリップル (3.3 V の矩形波) で入力 (オーディオインターフェースなど) が飽和し、「ピー」という音やノイズが出ることがあります。
          レベルメーターが適正に見えていても起こります
        - PWM のレベル (3125 段階) は、3 次のノイズシェーピング (v0.14.0 より前は 1 次) と TPDF ディザ付きで量子化されます
        - 1 サンプルを 5 つの PWM 周期に分けて出力します (PWM キャリア: 48 kHz ではなく 240 kHz)。キャリアをフィルタで取り除きやすく、
          アクティブスピーカーで「ピー」という音が出にくくなります (`SPMS1_PWM_AUDIO_SUBPERIODS`: 1、5)
    - RP2350 のシステムクロック (sysclk)
        - 標準の 150 MHz で、オーバークロックしません。Arduino IDE の "Tools" メニューの "CPU Speed" は 150 MHz のままに
          してください
        - 1 サンプルがちょうど 3125 クロックなので、サンプリングレートは Pico のクロックに対して正確に 48 kHz です
        - I2S
            - ビットクロック (BCLK) だけは、最大 7 ns ほど間隔が揺れます。ただし、毎サンプル同じ形の揺れです。音に影響が
              出るとしても 48 kHz の倍数の付近で、高すぎて聞こえません
            - 上記の DAC は BCLK から内部のクロックを作るので、揺れはそこでさらにならされるはずです
            - BCLK の揺れもなくすには、"spms1_synth.h" で `SPMS1_KEEP_SYSTEM_CLOCK` を 0 にしてください
              (153.6 MHz にオーバークロックします)


改造に必要なソフトウェア
------------------------

- [Arduino IDE](https://www.arduino.cc/en/software)
    - スケッチは "spms1" フォルダです。"spms1/spms1.ino" を開いてください。エディタ、README、ツール類は
      その外側のこのフォルダにあります
- Arduino-Pico = Raspberry Pi Pico/RP2040/RP2350 (by Earle F. Philhower, III) コア
    - 追加のボードマネージャ URL: <https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json>
    - このスケッチはバージョン 6.5.0 で動作確認しています: <https://github.com/earlephilhower/arduino-pico/releases/tag/6.5.0>
    - 情報: <https://github.com/earlephilhower/arduino-pico>
    - ボード: "Raspberry Pi Pico 2"、"ツール" メニューの USB Stack: "Adafruit TinyUSB"
    - Flash Size: "4MB (no FS)" (デフォルト)。保存したプログラムはファイルシステムの手前に置くので、ファイルシステムの
      あるビルドでは見つけられません
- または、Arduino なしで: [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk)、CMake、GCC 15 (arm-none-eabi)
    - 同じシンセで、USB MIDI、UART MIDI、保存したプログラムも、USB シリアルの Debug Print も同じです
    - Pico SDK のバージョン 2.3.1 (サブモジュール "lib/tinyusb" が必要) を使い、実機 (I2S) で確認しています: <https://github.com/raspberrypi/pico-sdk/tree/2.3.1>
    - "spms1_type2" で、Pico SDK とツールチェインのフォルダーを指定して次を実行し、できた
      "build/pico_sdk/spms1_pico_sdk.uf2" を Pico 2 にコピーします

      ```
      cmake -S pico_sdk -B build/pico_sdk -DPICO_SDK_PATH=... -DPICO_TOOLCHAIN_PATH=...
      cmake --build build/pico_sdk -j
      ```

    - 1 つ目のコマンドのオプション: `-DSPMS1_PWM_AUDIO=ON` で PWM Audio、`-DSPMS1_NO_SAVE=ON` で Save なし、
      `-DSPMS1_TEST_PHRASE=ON` でフレーズを自動演奏します (MIDI 機器なしのテスト用)
    - ピンは "pico_sdk/main.c" の先頭にあります
- Spinel
    - リリース: 2026.12.22.1 <https://github.com/matz/spinel/tree/2026.12.22.1>
    - Spinel の出力ファイル "spms1_main.c" に手を入れる必要はありません。Spinel で
      `--ext-init Spms1_main --ext-entry Spms1.process_buffer` を付けて生成します。`Spms1_main()` がシンセを
      準備し、`sp_Spms1_s_process_buffer()` が 1 バッファを作って戻ります。スケッチの `loop1()` がこれを、Spinel の
      ヘッダーの約束どおり `Spms1_main_try` を通して呼び、Ruby の raise をクラス名とメッセージとして受け取ります
      ("spms1/spms1_run.h"。SPMS-1 Web 以外のホストと共有)。
      本スケッチの "spinel_rt_mcu_cold.h" ("spinel_rt.h" の最後で読み込み) が `sp_Spms1_s_process_buffer` を
      `__attribute__((section(".time_critical"), flatten))` 付きで宣言し、シンセ本体を RAM に置きます
    - 本体が演奏中に呼ぶ関数 ("spms1_midi_state.h" の MIDI 読み出しと "spms1_synth.cpp" の音声出力) も
      `SPMS1_RAM_FUNC` で RAM に置きます。flash にあると、core 0 の USB のコードと共有の
      XIP キャッシュ経由で読まれ、MIDI が続くとキャッシュが追い出されてシンセのバッファ処理が遅れます
    - シグナルバスはスケッチ側の C 配列で、"spms1_bus.h" にあります。"spinel_rt_mcu_cold.h" が
      "spinel_rt.h" の最後でこれを読み込むので、バスの読み書きは検査付きの Spinel の配列を通らず、
      ロード 1 つ、ストア 1 つにインライン展開されます。サンプルごとの振り分けがモジュールのたびに読む
      モジュールの実行順も同じく C 配列で、シンセがバッファごとにパラメータのたびに読む CC の値と NRPN の
      テーブルの読み出しも "spms1_midi_read.h" からインライン展開されます
    - クランプは、同じように読み込む "spms1_dsp.h" の 2 つの Float の大きい方と小さい方で、Ruby なら
      比較して選ぶところがそれぞれ 1 命令 (`vmaxnm.f32` か `vminnm.f32`) になります。コーラスのディレイラインも
      ここにあり (v0.14.0 から)、シグナルバスと同じく C 配列なので、3 次補間が 1 タップで読む 4 サンプルは
      ロード 4 つになります (補間そのものは Ruby です)
    - "spms1_main.c" は "spms1" で
      `spinel spms1_main.rb -c --rbs sig --ext-init Spms1_main --ext-entry Spms1.process_buffer` を実行して生成し、"spms1_type2" で
      `sh spinel_mcu/after_spinel.sh spms1/spms1_main.c` を実行して手を加えます (理由はそのスクリプトに
      あります。"sim_render/build.sh" は両方を行います)。"spms1/sig" の
      型シードがフィルタの状態、パラメータのスムージング、バスへの書き込みをボックス化させずに保ちます。
      必要な理由は "spms1/sig/spms1_filter.rbs"、"spms1/sig/spms1_dsp.rbs"、"spms1/sig/spms1_framework.rbs"
      にあります
- mruby/c ("spms1/src/mrubyc" に同梱。インストールは不要です)
    - コミット: 1060f51 <https://github.com/mrubyc/mrubyc/tree/1060f51>
    - Ruby のスクリプトの VM です ([Ruby のスクリプト](./spms1_development.ja.md#ruby-のスクリプト) を参照)。Ruby のフレーズ "spms1_phrase.rb" も
      動かせます。フレーズはデフォルトでは VM を使わない C のもので、スケッチには入りません。Ruby のものを変更するには、mruby の mrbc も必要です
      ([C か Ruby のフレーズ](./spms1_development.ja.md#c-か-ruby-のフレーズ) を参照)
- mruby ("spms1/src/mruby" に同梱。インストールは不要です)
    - リリース: 4.1.1 <https://github.com/mruby/mruby/tree/4.1.1>
    - スクリプト用の、もう 1 つの VM です。使える Ruby の範囲が広く、ビルドのときに選べます ([Ruby のスクリプト](./spms1_development.ja.md#ruby-のスクリプト) を参照)。フレーズも動かせます
- Ruby (CRuby): パッチの番号や初期パッチを変えるとき、モジュールを追加するとき。これらは
  "spms1_patch.yaml" にまとめてあり、`ruby patch_gen/spms1_patch_gen.rb` が "spms1/spms1_patch.rb"
  ("spms1/spms1_main.rb" が読み込みます)、"spms1/spms1_default_patch.h" の初期パッチ (Reset 用に
  "spms1/spms1_midi_state.h" が読み込みます)、"spms1/spms1_parameters.h" (パラメータのバッファごとの関数を、
  サンプルごとのループの関数の外に置く宣言)、"spms1_editor.html" のテーブル、"spms1_patching.ja.md" と
  "spms1_patching.md" の NRPN の表、"spms1/spms1_main.rb" のループの配線
  ([モジュールの追加](./spms1_development.ja.md#モジュールの追加) を参照) に
  書き出します。実行したあと、"spms1/spms1_main.c" を生成し直してください。`--check` は、ファイルが
  最新かどうかを調べるだけです


使い方
------

### ビルド済みバイナリ

- "bin" フォルダの "spms1_i2s.ino.uf2" は Raspberry Pi Pico 2 と、Pimoroni Pico Audio Pack、
  Adafruit PCM5102 I2S DAC、または GY-PCM5102 用です
- "bin" フォルダの "spms1_pwm_audio.ino.uf2" は Raspberry Pi Pico 2 と PWM Audio 出力用で、L は GP28、R は GP27 でビルドされています


### はじめかた

起動時の音から自分のパッチまで、一段ずつ進む道筋です。デフォルトのパッチの[ブロック図](#ブロック図)を
手元に置いて進めます。図のモジュールは、エディタの Controls タブのパネル、Patch タブのノードと同じです。
"spms1_editor.html" を開き（[Web エディタ](#web-エディタ)を参照）、"MIDI Out" でシンセか SPMS-1 Web (Built-in) を選びます。

1. お気に入り: Controls タブは "Show favorites only" にチェックが入った状態で開き、デフォルトのパッチで
   お気に入りになっている 22 個のパラメータを表示します:
   Pitch 1 Glide・Bend Amt、EG 1 Attack・Decay・Sustain、LFO 1 Wave・Rate・Level、Osc 1 Wave・PW・Pitch Mod 2 Amt・PW Mod 2 Amt (LFO 1)、
   Filter 2 Cutoff・Resonance・Pitch Amt・Mod 1 Amt (EG 1)・Mod 2 Amt (LFO 1)、
   Amp 1 Gain 2・Distortion、Chorus 1 Mix、Delay 1 Mix・Time。
   Recall Factory の #9、Fat Bass Lead は、Osc 2 とサブ・オシレータも混ぜた音で、お気に入りが 49 個あり、もっといろいろ動かせます。
   #10、HP-LP Lead と #11、Fat HP-LP Lead は、この 2 つの Filter 1 をハイパスにしたもので、Filter 1 Cutoff (CC#48) を上げると低音が減ります。
   気に入ったものは星で追加できます。Osc 2 の各 Pitch Mod Amt は Osc 1 と、Filter 1 の Resonance（CC なし）以外の
   各パラメータは Filter 2 と同じ CC なので、片方のスライダーを動かすと、表示されているかどうかに関わらず相手も一緒に動きます
2. CC のあるパラメータ: "Show favorites only" のチェックを外すと、CC のあるパラメータがすべて表示されます。
   デフォルトのパッチでの働きと起動時の値は、ブロック図の下に説明があります。MIDI コントローラのつまみでも
   動かせます
3. CC のないパラメータ: "Show parameters with no CC" にチェックを入れると、残りが青で表示されます
   （Mixer 1 の各レベルや Pitch 1 の Out 2 Bend Sw など）。そのスライダーはスロットが保持する値を設定し、NRPN で
   送られます
4. パッチの変更: Patch タブでは、パッチがすべての入力とパラメータを含む図そのものとして表示されます。
   出力から入力やパラメータへワイヤーをドラッグすると、その供給元が変わります。パッチングの
   [例](./spms1_patching.ja.md#例)に、配線の仕方付きのアイデアがあります

Undo で変更を戻せます。Reset Values は値を戻して配線は保ち、Init は音作りの出発点になるニュートラルなパッチ、Initial にします。
起動時の音は Recall Factory の #8、Bass Lead で、#9、Fat Bass Lead はより厚い音、#10 と #11 はその 2 つのフィルタをハイパスとローパスの直列にしたものです。
パッチは Save (JSON ファイル) で、またはシンセ本体に Save to Device でプログラム #0-7 として保存でき、プログラム・チェンジ #0-7 で呼び出せます。


### Web エディタ

- Web MIDI API を使う、プラットフォームを問わないパラメータ・コントローラ: "spms1_editor.html"
    - スクロールでヘッダーが見えなくなると、ウィンドウの右上にもタブを表示します。Controls タブと Patch タブは、
      戻ったときにスクロール位置も元に戻ります
    - Web MIDI が使えないか許可されないときは、MIDI 設定の下にその旨を表示します。その場合も SPMS-1 Web (Built-in)
      は鳴らせます
    - Controls タブには各パラメータのスライダーが並び、CC のないものは青で表示され、"Show parameters
      with no CC"（デフォルトはチェックなし）にチェックを入れない限り、CC を割り当てるかお気に入りにするまで隠れます。
      チェックの状態は覚えておきます。CC のないパラメータのスライダーは、スロットが保持する値を NRPN で送って設定します。
      表示するパラメータが 1 つもないモジュールも、パネルはタイトルだけ表示します
    - "Show favorites only"（デフォルトはチェックあり）にチェックが入っていると、CC の有無にかかわらず、お気に入り（★）に
      したパラメータだけを表示します。チェックの状態は覚えておきます
    - そこでは、パネルの見出しをドラッグすると、同じ列の中でも別の列へでもパネルを動かせます（列が 2 つか 4 つ
      並ぶ幅のとき）。1 列のとき（スマホなど）は、見出しの右の ▲▼ で、隣のパネルと入れ替えて 1 つずつ上下に
      動かせます。1 列の並びは列を順につなげたものなので、列の端を越えると隣の列に移ります。パネルの位置は
      ブラウザに覚えておき、どのパッチでも同じです。Reset Layout で最初の並び（1 列目にモジュレーションの
      General、Pitch 1〜LFO 1 と Mixer 1、2 列目に音源の Osc 1〜Mixer 2、3 列目に Filter 1 と Filter 2、4 列目に Amp 1〜Delay 1）に戻ります。パネルの移動と Reset Layout も、
      パッチの変更と同じく Undo で戻せます
    - そこではパラメータ名の後ろにカッコで補足が付きます。Noise 1 Color の "(White to Red)" のような範囲か、
      レベルやモジュレーション量では、Mixer 2 Level 3 の "(Osc 1 Sub)" のように、それが掛かる入力に
      パッチでつながっているものです。後者は結線を変えるとそれに従います。Patch タブでは名前のツールチップに出ます
    - 値がシンセでどうなるか (Filter 1 Cutoff の "2.09 kHz, C7"、Filter 1 Resonance の "Q 4.00" など) が、どちらのタブでも値の
      ツールチップに出ます。スライダーを動かしている間は、つまみの上にも出ます。モジュレーション量の "at +1.0" は、入力が +1.0 のときの深さで、
      Pol と Sw も含みます
    - パラメータ名の左にある薄い星をクリックすると、お気に入りになり、星がそのモジュールの色に、行の背景がその色の淡い色になります。
      Patch タブでも、その行の背景が淡い色になります。お気に入りはパッチ（JSON）に保存され、他の変更と同じく
      Undo できます。名前と同じく、SysEx が使えればシンセにも送り、シンセは音には使わず、Save でパッチと一緒に保存します (Get Patch で戻ります)。Load、Recall、Recall Factory、Init では、お気に入りとノードの配置も、そのパッチのものに替わります。
      Get Patch でなく MIDI In に届いたパッチとリセットには含まれないので、そのままです
    - Patch タブでは、値をつまみのように上下にドラッグして変えられます。Shift を押すと細かく動き、
      編集中の値はホイールでも 1 ずつ動かせます
    - Patch タブでは、離れたノードどうしも縮小せずにつなげます。結線をドラッグしてキャンバスの端に寄せると、
      その方向へ表示が動きます。出力をクリックすると、それをつかんだまま表示を動かしたり拡大縮小したりでき、
      入力をクリックするとつながります（Esc か背景のクリックで取り消し）。入力やパラメータの
      ポートか接続元の表示をクリックすると、つなげる出力がノードごとに一覧で出て、そこから選べます。
      文字を打つと絞り込めます
    - 設定・表示する値はどれも、シンセが使う範囲の 4〜124 です。MIDI In やパッチファイルから範囲外の値が届いたら、
      近い方の端に寄せます。シンセにとっては同じ値です
    - Reset Values は、各 CC の値と、CC のないパラメータの値を、パッチを最後に読み込んだか保存したとき (Load、Recall、
      追従したプログラム・チェンジ、Store、Save to Device、Init) の値に戻して送ります。Shift を押しながらなら、Initial の
      値に戻します。どの変更もすぐ送るのと同じです。結線はそのままです
    - Scope タブでは、SPMS-1 Web の音か、オーディオ入力 (オーディオインターフェース経由の実機など) の波形とスペクトルを
      表示します。波形は、最後のノートの 1〜8 周期か 2〜50 ms で、Gain (Auto、または ×1〜×32) をかけられます。スペクトルは、
      周波数を Linear か Log、レベルを dB、Linear、Normalized (最大の成分を 1) で表示し、最後のノートの倍音の位置を上に、
      ナイキスト周波数を超えた倍音が折り返す位置を下に印で示します。Freeze で止まります。Beside Controls をオンにすると、
      同じ設定のまま Controls タブの右半分にも表示します (幅 801 px 以上)。設定は覚えておきます
- 音を出して試すためのソフトウェア鍵盤を内蔵しています
    - 鍵盤の横にピッチベンドホイール（-8192〜+8191、離すと中央に戻ります）と、パッチで Mod Wheel に割り当てた
      CC を動かすモジュレーションホイールと、Breath に割り当てた CC を動かすブレスホイールがあります
    - 見出しをクリックすると隠れ、パッチエディタやコントロールがその高さまで広がります。どちらの状態かは
      覚えておき、隠れている間も PC キーボードのキーで弾けます (Z と X でオクターブを変えられます)。バーには
      オクターブボタン、Hold、Panic が残り、隠しても Hold は切れません
    - Panic は All Sound Off を送り、ピッチベンドを中央に戻します。MIDI In に届いたチャンネルモードメッセージには、
      シンセと同じように (下記) エディタも従います。CC#120〜127 はパラメータに割り当てられません
- グラフィカルなパッチエディタを Patch タブに内蔵しています
    - モジュールの出力を入力やパラメータへ配線し、実行順と CC の割り当てを設定します
    - 各モジュールのパラメータをすべて表示し、CC のないものは青で示します。配線はいつも行き先のパラメータに
      つながります
    - 鍵盤のシグナルと Mod Wheel、Breath は Controller ノードに、値がパッチの一部になる General 1・2 は、シンセにはない
      モジュールですが、便宜上 General ノード（Controls タブでは General パネル）に分けて表示します
    - パッチを JSON で保存・読み込みします ("patches/Bass_Lead-spms1_type2.json" は Bass Lead (デフォルトのパッチ) を、"patches/Initial-spms1_type2.json" は Initial をエディタの Save で保存したものです。"patches/Factory_Presets-spms1_type2.json" は、ファクトリー・プログラム (#8 から) をユーザー・プリセット (#0 から) にしたもので、Load All で読み込みます。ユーザー・プリセットはすべて置き換わります)
    - ブラウザーにパッチを 8 つ (ユーザー・プリセット #0-7、Presets パネル) 保存できます。
      Store (to Browser) で名前 (ASCII 32 文字まで、パッチの名前になります) を付けて保存し、Recall (from Browser)
      で読み込みます (空のものは、番号が 8 つ上のファクトリー・プログラム (#0-3 なら #8-11)、それもなければ Initial)。Clear で 1 つを空にできます。Undo Store で、最後の Store、Clear (または Save to Device) で上書きしたものを
      ブラウザー側だけ戻せます (もう一度でやり直し)。Save All と Load All で、まとめて JSON ファイルに保存・読み込みできます。
      Recall Factory では、シンセにもあるファクトリー・プログラム (#8 の Bass Lead (デフォルトのパッチ)、#9 の Fat Bass Lead、#10 の HP-LP Lead、#11 の Fat HP-LP Lead) を読み込みます
    - JSON で保存したりコピーしたりするパッチでは、Save to Device と同じく、Mod Wheel か Breath だけに割り当てた CC を起動時の値 (0.0) にします。
      どちらも設定するものではなく演奏で動かすものだからです。Send Patch は今の位置を送ります
    - パッチを MIDI バイト列 (NRPN か SysEx) または NRPN リストとしてコピーするか、Web MIDI で送信します
    - パッチ全体 (Send Patch、MIDI Out の選び直し) と、Init や Load による変更 (その Undo と Redo も) は、Mute のオンとオフ (NRPN の Mute) で挟んで送るので、
      送信途中のパッチの音は聞こえません。"Mute while loading" (デフォルトでオン) にすると、コピーするパッチも同じです。
      それ以外の変更は、そのまま送ります。パッチ全体は、ブラウザが許せば (SPMS-1 Web にはいつも) SysEx で、それ以外は
      NRPN で送ります。デフォルトのパッチは、SysEx で約 600 バイト (31250 bps の UART MIDI で約 0.2 秒)、NRPN で約 2,400 バイト
      (31250 bps で約 0.8 秒、USB MIDI で約 0.5 秒) です
    - Mute ボタンでシンセをミュート (NRPN の Mute) して、音を出さずにパッチを変えられます。MIDI In に届いた Mute も
      ボタンに表示します。MIDI In に届いたリセット (NRPN の Reset) では、エディタのパッチも Initial になります
    - Save to Device で、パッチをシンセのフラッシュに、選んだプログラム #0-7 として名前 (32 文字、SysEx) と一緒に
      保存し (NRPN の Program と Save)、ブラウザーにも同じ番号のユーザー・プリセットとして保存します。シンセは電源投入時に
      #0 (保存がなければ #8) を読み込みます。Program Change ボタンでプログラム・チェンジ #0-11 を送ると (MIDI In に届いたときも)、シンセが
      そのプログラムを呼び出します (保存がなければ、番号が 8 つ上のファクトリー・プログラム (#0-3 なら #8-11)、それもなければ Initial)。ファクトリー・プログラムか、その番号のユーザー・プリセットを Save to Device で書いていれば (その後 Store で
      書き換えていなければ。番号付けの同じ版のエディタのとき)、エディタにもそれを表示し、何も送らずにそこから編集を続けられます。そうでなければエディタの
      パッチはそのままで、その後の変更は呼び出したプログラムに送られます。エディタのパッチをシンセに送るには Send Patch を
      押します (押すまで点線で示します)。代わりに Get Patch でシンセのパッチを取り込むこともでき、表示がシンセと違うかもしれない
      とき (別のエディタから保存した場合など) も同じです。SPMS-1 Web では、ページを開いてから保存したプログラムだけを表示します。
      その横の Clear で、選んだプログラムをシンセの保存なしにします (NRPN の Clear)
    - パッチの名前 (SysEx) を、パッチ全体と一緒に、また名前が変わるたびに送るので、シンセの名前 (デバッグプリントに表示) は
      エディタの名前と同じになります。エディタが追従しないプログラム・チェンジの後は、Send Patch まで送りません
    - Get Patch で、シンセのパッチ (電源投入時に読み込んだ保存パッチや、プログラム・チェンジの後のものなど) を MIDI In で取り込みます
      (NRPN の Dump。名前、お気に入り、ノードの配置は SysEx で)。Undo で取り込む前に戻り、それをシンセにも送ります。
      それ以外では、"MIDI Out" でデバイスを選んだときや Send Patch で、エディタのパッチがシンセのパッチに置き換わります
    - サイドパネル (Patch、Run Order、Export) は見出しのクリックで畳め、それぞれの状態を覚えておきます。
      3 つとも畳むと、空いた幅まで配線図が広がります
    - Script タブでは、シンセを演奏する Ruby のスクリプトを、ブラウザで動かすか、実機に送って ("Send to Device") 動かします。例を選ぶか、
      自分で書きます。[スクリプト](./spms1_scripting.ja.md) を参照してください
- SPMS-1 (type-2) Web (略して SPMS-1 Web): エディタに組み込まれたシンセサイザー本体 ("spms1_web_synth.js")
    - "MIDI Out" で "SPMS-1 Web (Built-in)" を選び、ソフトウェア鍵盤 (または "MIDI In" の MIDI キーボード) で演奏します
    - "MIDI In" の "Browser MIDI Link" は、対応する別のページ ([PRMC-1](https://github.com/risgk/midi_controller_prmc1) Web など) の
      MIDI メッセージを、仮想 MIDI ポートも Web MIDI も使わずに受け取ります。同じ Web ブラウザで、両方を同じサイトで開くか、
      両方をローカルファイルで開きます
        - タイミングは Web ブラウザ次第です。テンポや音の安定が大事な演奏には、実機と MIDI を使ってください
    - "SPMS-1 Web (Built-in, +6 dB)": 6 dB 大きく、他の音源に近い音量です (-2 dBFS を超えるピークは丸めます)
        - "+6 dB" なしは実機と同じ音です (実機と比べるときなど)
        - Amp 1 Gain 2 (や Amp 1 Distortion) を大きく上げると、丸めたピークが歪んで聞こえることがあります
    - "spms1_main.c" を WebAssembly として Web ブラウザで動かすので、実機と同じ音がします
    - [web/README.md](./web/README.md) を参照してください


### MIDI の設定

- MIDI チャンネル: チャンネル 1
- チャンネルモードメッセージ: All Sound Off (CC#120)、All Notes Off (CC#123)、Omni Off、Omni On、Mono On、
  Poly On (CC#124〜127) は、鍵盤を離したときと同じようにすべてのノートを終え、エンベロープはリリースに入ります。
  Reset All Controllers (CC#121) はピッチベンドを中央に、モジュレーションホイール (CC#1) を 0 に戻し、NRPN の
  選択を解除します。ほかの CC (パラメータの CC) はそのままです。CC#120〜127 はコントロールではなく、CC の値として
  保存しません
- USB MIDI 入力
    - 製造者ディスクリプタ: "ISGK Instruments"
    - デバイス名: "SPMS-1 (type-2)"
- UART MIDI 入力
    - 速度: 31250 bps
    - GP4 ピンと GP5 ピンを TX と RX に、`SerialPIO` で使います
    - `SPMS1_UART_MIDI_TX_PIN` と `SPMS1_UART_MIDI_RX_PIN` を書き換えれば、TX と RX の入れ替えを含め、
      どのピンでも使えます
    - DIN/TRS MIDI は、たとえば Adafruit MIDI FeatherWing Kit などを使う (そして手を入れる) ことで利用できます
        - Adafruit [MIDI FeatherWing Kit](https://www.adafruit.com/product/4740) (Product ID: 4740)
        - M5Stack [Midi Unit with DIN Connector (SAM2695)](https://shop.m5stack.com/products/midi-unit-with-din-connector-sam2695) (SKU: U187) のセパレートモード
        - Kinoshita Laboratory [MIDI-UART interface-san Kit](https://www.tindie.com/products/kinoshitalab/midi-uart-interface-san-kit/)
        - 木下研究所 [MIDI-UARTインターフェースさん キット](https://www.switch-science.com/products/8117) (日本国内発送のみ)
        - necobit電子 [MIDI Unit for GROVE](https://necobit.com/denshi/grove-midi-unit/) (日本国内発送のみ)
        - necobit電子 [MIDI Unit Mini for GROVE](https://necobit.com/denshi/midi-unit-mini-for-grove/) (日本国内発送のみ)


### レイテンシ

MIDI メッセージを受けてから音が出るまで、およそ 4 ms です。

- 64 サンプルの出力バッファが 2 つ: 2.7 ms
- MIDI はバッファごとに 1 回読むので、最大でもう 1 つ分待ちます: 1.3 ms

これはシンセ自身の分で、MIDI の伝送と DAC の分はこの上に乗ります。


### [MIDI インプリメンテーション・チャート](./spms1_midi_chart.md)


### ブロック図

デフォルトのパッチです。実線の矢印がオーディオ信号を、破線の矢印がコントロール信号を運びます。

```mermaid
flowchart LR
  KBD([Keyboard])
  PITCH[Pitch 1]
  LFO[LFO 1]
  EG[EG 1]
  EG2[EG 2]
  OSC[Osc 1]
  OSC2[Osc 2]
  NOISE[Noise 1]
  MIX2[Mixer 2]
  FILTER[Filter 1]
  FILTER2[Filter 2]
  AMP[Amp 1]
  CHORUS[Chorus 1]
  DELAY[Delay 1]
  OUT([Audio Out])

  OSC -->|In 1| MIX2
  OSC2 -->|In 2| MIX2
  OSC -->|In 3, Sub| MIX2
  NOISE -->|In 4| MIX2
  MIX2 -->|In 1| FILTER
  MIX2 -->|In 1, Gain 0| FILTER2
  FILTER -->|In 2| FILTER2
  FILTER -->|In 1, Gain 0| AMP
  FILTER2 -->|In 2| AMP
  AMP --> CHORUS
  CHORUS -->|L| DELAY
  CHORUS -->|R| DELAY
  DELAY -->|L| OUT
  DELAY -->|R| OUT

  KBD -. Note Gate .-> EG
  KBD -. Note Gate .-> EG2
  KBD -. Note Pitch .-> PITCH
  KBD -. Note Gate .-> PITCH
  KBD -. Pitch Bend .-> PITCH
  PITCH -. Out 1 .-> OSC
  EG -. Pitch Mod 1, PW Mod 1 .-> OSC
  LFO -. Pitch Mod 2, PW Mod 2 .-> OSC
  PITCH -. Out 2 .-> OSC2
  EG -. Pitch Mod 1, PW Mod 1 .-> OSC2
  LFO -. Pitch Mod 2, PW Mod 2 .-> OSC2
  EG -. Mod 1 .-> FILTER
  LFO -. Mod 2 .-> FILTER
  PITCH -. Out 1 .-> FILTER
  EG -. Mod 1 .-> FILTER2
  LFO -. Mod 2 .-> FILTER2
  PITCH -. Out 1 .-> FILTER2
  EG -. Mod 1 .-> AMP
  EG2 -. Mod 2 .-> AMP
  OSC -. Sync .-> OSC2
  KBD -. Note Gate .-> LFO
  KBD -. Mod Wheel .-> LFO
```

Osc 2 のシンクと LFO 1 のリセットは、Osc 1 のノコギリ波と Note Gate から結線されていますが、スイッチが起動時オフなので、
オンにするまで効きません。モジュレーションホイールは LFO 1 の Level Mod In に入ります。
2 つのフィルタはデフォルトでは直列で、Mixer 2 → Filter 1 → Filter 2 → アンプとつながり、同じ CC で動く
4 次（24 dB/oct）のローパス 1 つになります。Filter 2 は Audio In 2 に Filter 1 を、Audio In 1 に Mixer 2 をゲイン 0.0 で
受け取り、アンプは Audio In 1 に Filter 1 をゲイン 0.0 で、Audio In 2 に Filter 2 を受け取るので、これらのゲインだけで
結線し直さずに並列にできます。Filter 1 の Audio In 2 には何もつながっていません。各オシレータのピッチとパルス幅には
モジュレーション入力が 2 つずつあり、どちらの組も同じ結線です（各 Mod 1 In に EG 1、各 Mod 2 In に LFO 1）。

モジュールは[実行順](./spms1_patching.ja.md#実行順)で、1 サンプルずつ処理されます。波形やカットオフ、ゲインといったパラメータは CC
から届くもので、この図では省いています。パラメータ名では Amount を Amt、Switch を Sw、Polarity を Pol と略しています。

ノートのピッチは Pitch 1 を通ってオシレータに届き、ノートからノートへ滑らかに移ります。ポルタメントです。
Pitch 1 Glide は CC#5 (MIDI 規格の Portamento Time) にあり、起動時は 0.0 です。そこではポルタメントはオフで、
ピッチを届いたとおりそのまま通します。Pitch 1 は 1 つのグライドから 2 つの出力を出します。Out 1 は Osc 1 と
両フィルタのキーボードトラッキングへ、Out 2 は Osc 2 へ届きます。Out 1 Glide Sw と Out 2 Glide Sw は
Glide を動かさずに、それぞれの出力のポルタメントをオン・オフします。どちらも CC#34 にあり、MIDI のスイッチと
同じく値 64 以上でオン、起動時は値 124 でオンです。グライドは Pitch 1 Gate In（デフォルトは Note Gate）が
オンの間だけ進みます。ノートとノートの間は止まっているので、休符の後のノートはそこから続きます。Pitch Bend は Pitch 1 Bend In に入ります。Bend In は
グライドの後で出力に足されるので、ベンドはすぐに効き、オシレータにも両フィルタのキーボードトラッキングにも
同じように届きます。Out 1 Bend Sw は CC#119、Out 2 Bend Sw は CC なしで、どちらも起動時はオンです。
片方をオフにすると（Out 1 は CC#119 を 64 未満に、Out 2 はカテゴリ 4 で）、その出力にはベンドが掛からないので、
Osc 2 だけをベンドできます。ホイールでシンク音色を Osc 1 に対してスイープできます。
Pitch 1 Bend Amt（CC#57）がベンドレンジで、1 目盛り半音ずつです。値 8 で上下 2 半音、値 28 で 1 オクターブ、
値 124 で 5 オクターブで、起動時は値 28 です。CC のない Bend Pol は起動時 +1.0 で、値 64 より下にするとベンドが逆向きになります。

例えば、ピッチベンドホイールでスイープするシンク音色は、エディタの Controls タブで、Recall Factory の #9 のお気に入りだけで作れます。
Mixer 2 Level 1 を下げ Level 2 を上げて（CC#42 = 4、CC#20 = 124）ミキサーを Osc 2 だけにし、Osc 2 Sync Sw をオンにして
（CC#112 = 124）Osc 1 にシンクさせ、Pitch 1 Out 1 Bend Sw をオフにします（CC#119 = 4）。Osc 1 はノートを保ち、
ホイールは Osc 2 だけをベンドします（起動時の Bend Amt では上端で 1 オクターブ上）。Osc 2 Pitch Coarse（CC#85）で
スイープの出発点を決めます。Out 1 につながるフィルタもノートに留まります。

LFO はオシレータの Pitch Mod 2 In と PW Mod 2 In に直接入ります。フィルタにも入りますが、Mod 2 Amt
（CC#25）が起動時 0.0 なので、上げるまでカットオフは動きません。エンベロープは Mod 1 Amt（CC#24）で
カットオフを動かし、起動時は 0.2（値 28）で、ピークで Cutoff（CC#74）から 2 オクターブ上まで開きます。
カットオフは起動時 0.7（値 88）です。
LFO は Osc 1 Pitch Mod 2 Amt（CC#13）でピッチへ入ります。起動時は 0.0 で、最大の値 124 では Osc 1 Pitch Mod 2 Pol の
起動時の +0.2 と合わせて、フルレベルの LFO がピッチを上下 1 オクターブ振ります。パルス幅へは
Osc 1 PW Mod 2 Amt（CC#103）で入り、起動時は 0.0 です。LFO 1 Level は起動時 1.0 なので、ビブラートは
CC#13 だけで 0〜1 オクターブ掛かります。Pitch 1 からのピッチは両フィルタの Pitch In にも入ります。キーボードトラッキング用です。
CC#9（Pitch Amt）を最大にするとカットオフがノートに半音ずつ追従し、ノート 60 では動きません。
Pitch Amt は起動時 0.0（値 4）なので、CC#9 を上げるまでは、カットオフはノートによらず CC#74 の位置のままです。
CC のない Pitch Pol は起動時 +1.0 で、値 64 より下にすると追従が逆向きになります。
エンベロープはオシレータの Osc 1 Pitch Mod 1 In と PW Mod 1 In にも入ります。ピッチエンベロープ用です。Pitch Mod 1 Amt
（CC#89）と PW Mod 1 Amt（CC#8）は起動時 0.0 で、オフです。モジュレーションの深さはどれも動かす先のレンジ全体に届くので、
ソースを音楽的な深さまで絞る仕事はモジュールに作り込まず、パッチの側に任せています。

Mixer 2 がフィルタの前でオーディオを足し合わせます。Osc 1 が In 1、Osc 2 が In 2、Osc 1 のサブが In 3、Noise 1 の Out が In 4 です。
それぞれ自分のレベルで足されます。Level 1（CC#42）は起動時 0.5 なので、デフォルトのパッチは Osc 1 を半分のレベルで鳴らし、ほかを足す余裕を残します。Level 2（CC#20）、Level 3（CC#21）、Level 4（CC#23）は起動時 0.0 なので、上げるまで Osc 2、サブ、ノイズは鳴りません。Osc 2 は Osc 1 と同じく Pitch 1 からノートを受け取り、自分の Pitch Coarse（CC#85）と
Pitch Fine（CC#76）で Osc 1 に対する音程を決めます。起動時は 10 セント高く、上げるとゆっくりうなります。Wave も自分のもので、CC#104 です（Osc 1 は CC#102）。それ以外は
Osc 1 に従います。各 Pitch Mod Amt には Osc 1 と同じ CC が割り当ててあるので、1 つの CC で両方が動きます。PW と PW Mod Amt には CC がありません。

Filter 1 と Filter 2 は直列で、4 次（24 dB/oct）のローパスになります。Filter 2 は Filter 1 と同じ CC と起動時の値を持ち、
それらの CC で両方が動きます。ただし Resonance だけは別で、Filter 2 のもの（CC#71）は起動時 Q 4.0、
Filter 1 のもの（CC なし）は最小の Q 0.71 なので、レゾナンスのピークは Filter 2 のものになります。それぞれのフィルタは Audio In 1 と Audio In 2 を Gain 1 と Gain 2
（CC なし、起動時は等倍）で受け取ります。ただし何もつながっていない Filter 1 の Gain 2 と、Mixer 2 から入る Filter 2 の Gain 1 は起動時 0.0 で、これを上げ、
Filter 2 の Gain 2 を下げ、Amp 1 の Gain 1 を上げると、フィルタが並列になります。
ファクトリー・プログラム #10 と #11 は、この結線のまま Filter 1 をハイパスにして、専用の CC を割り当てたものです（[spms1_patching.ja.md](spms1_patching.ja.md) の「Filter 1 と Filter 2」参照）。Amp 1 は Audio In 1 に Filter 1 を Gain 1（CC なし、起動時 0.0 で無音）で、Audio In 2 に Filter 2 を Gain 2（CC#15）で
受け取ります。

アンプまではモノラルです。コーラスがそれを受け取って左右 2 つを出し、ディレイが左右を受け取って分けた
まま運び、その 2 つの出力が最終出力の左右になります。

以上はどれも固定ではありません。実行順も、上の図のすべての矢印も、どの CC がどのパラメータに入るかも、
NRPN が書き換えます。[パッチ](./spms1_patching.ja.md)を参照してください。


ドキュメント
------------

- [パッチ](./spms1_patching.ja.md): 実行順、フィルタ・Chorus 1・Delay 1 の詳細、NRPN によるパッチの編集
  (表、知っておきたいレンジ、例、注意点)
- [スクリプト](./spms1_scripting.ja.md): シンセを演奏したり、MIDI を加工したりする Ruby のスクリプト (ブラウザと実機)
- [開発](./spms1_development.ja.md): デバッグプリント、PC シミュレーター、モジュールの追加、処理負荷の見積もり、
  GitHub Actions、Spinel の更新、生成コードの確認
- [MIDI インプリメンテーション・チャート](./spms1_midi_chart.md)


SPMS-1 (type-2) のライセンス
----------------------------

```
MIDI Synthesizer SPMS-1 (type-2) by ISGK Instruments (Ryo Ishigaki) is marked with CC0 1.0.
To view a copy of this license, visit https://creativecommons.org/publicdomain/zero/1.0/
```

- 対象ファイル: このフォルダー ("spms1_type2") のすべてのファイル。ただし、下に挙げる他のソフトウェア (Spinel、mruby、mruby/c) の
  ファイルと、ライセンス文 ("bin/licenses" と "web/licenses") を除きます
    - "spms1_web_synth.js"、"spms1_web_script.js" と "bin" の UF2 ファイルは、これらのファイルからビルドしたもので、それぞれのライセンスの他のソフトウェアも
      含みます (下記を参照)


Spinel のライセンス
-------------------

```
Copyright (c) 2024- Yukihiro Matsumoto (matz@ruby.or.jp)

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

- ベースリリース: 2026.12.22.1 <https://github.com/matz/spinel/tree/2026.12.22.1>
- 対象ファイル: `spms1/spinel_rt*.h*`, `spms1/mruby_*.*`, `spms1/unicase.*`, `spms1/sp_*.*`, `spms1/re_*.*`, `spms1/spnl/**`, `spms1/sprs/**`, `sim_spinel/win32/**`, `spinel_mcu/*`
    - 注: ランタイムの一部のファイルは、MCU 向けに ISGK Instruments (Ryo Ishigaki) が変更しています


mruby のライセンス
------------------

```
Copyright (c) 2010- mruby developers

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense,
and/or sell copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

- 対象ファイル: Spinel が mruby から取り入れた `spms1/re_*.*`、`spms1/unicase.*`、`spms1/mruby_bigint*.*`、`spms1/mruby_dtoa*.*`、
  `spms1/sp_bigint.h` (一部は Spinel 独自)。および `spms1/src/mruby/*`


mruby/c のライセンス
--------------------

```
BSD 3-Clause License

Copyright (C) 2015-     Kyushu Institute of Technology All right reserved.
Copyright (C) 2015-2026 Shimane IT Open-Innovation Center.All right reserved.
Copyright (C) 2026-     Shimane Institute for Industrial Technology.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

- ベースコミット: 1060f51 <https://github.com/mrubyc/mrubyc/tree/1060f51>
- 対象ファイル: `spms1/src/mrubyc/*`
    - 注: ISGK Instruments (Ryo Ishigaki) が、本スケッチ向けに `vm_config.h` と `hal.h` を変更し、ほかのファイルの
      一部の関数に RAM に置く印 (`MRBC_RAM_FUNC`) を付けています
    - v0.16.0 までの UF2 ファイルと SPMS-1 Web には mruby/c が含まれます。v0.18.0 からの UF2 ファイル (スクリプト用) と、
      "spms1_web_script.js" にも含まれます


UF2 ファイルに含まれる他のソフトウェアのライセンス
--------------------------------------------------

- "bin" の UF2 ファイルには、次のソフトウェアもそれぞれのライセンスで含まれています。ライセンスは "bin/licenses" にあります:
    - [Arduino-Pico](https://github.com/earlephilhower/arduino-pico) (ArduinoCore-API を含む): LGPL 2.1
    - [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk): BSD 3-Clause
    - [TinyUSB](https://github.com/hathach/tinyusb)、[Adafruit TinyUSB Library for Arduino](https://github.com/adafruit/Adafruit_TinyUSB_Arduino): MIT
    - [newlib](https://sourceware.org/newlib/): BSD など
    - スケッチから、これらの別の版でビルドし直せます
- SPMS-1 Web ("spms1_web_synth.js") には、Emscripten の C ライブラリの一部 (Emscripten と musl) も含まれています。ライセンスは
  "web/licenses" と、ファイルの先頭にあります

- "spms1_web_script.js" には、mruby のコンパイラ (mruby-compiler と Prism、MIT) と、上と同じライブラリも含まれています。ライセンスは
  "web/licenses" と、ファイルの先頭にあります