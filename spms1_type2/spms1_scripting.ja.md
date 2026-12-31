MIDI Synthesizer SPMS-1 (type-2): スクリプト
============================================

- [README](./README.ja.md) / [English](./spms1_scripting.md)

Ruby のスクリプトで、シンセを演奏したり、シンセに届く MIDI を途中で受け取ったりできます。弾いたものを加工する、何かを加える、自動で演奏する、といった使い方です。
ボードのピンにつないだつまみ、ボタン、LED も使えます。同じスクリプトが、ブラウザでも実機でも動きます。作りについては [開発](./spms1_development.ja.md#ruby-のスクリプト) を参照してください。


## はじめに

1. エディタの Script タブを開き、例を選ぶか、スクリプトを書きます
2. "MIDI Out" で "SPMS-1 Web (Built-in)" を選び、"Run" を押すと、ブラウザで動きます。スクリプトが使うつまみ、ボタン、LED と、I2C の Unit 8Angle と Unit ByteSwitch は、画面に出ます
3. "MIDI In" と "MIDI Out" で実機を選び、"Send to Device" を押すと、実機のフラッシュに保存し、すぐに動かします。電源を入れたときにも動きます

- 実機に保存できるスクリプトは 1 つで、コンパイルした後の大きさで約 32 KB までです。"Clear Device" で消すと、今までどおり MIDI で鳴るシンセに戻ります
- "Check Device" で、スクリプトが動いているかと、最後に表示した行 (`puts`、`print`、`p`、`printf`) を確かめられます
- パッチとスクリプトは別のものです。スクリプトが動いている間も、エディタで音色を編集できます

いちばん短い例です。届いた MIDI を、そのままシンセに渡します。

```ruby
synth = SPMS1.new
midi_in = SPMS1::MIDIIn.new

loop do
  while message = midi_in.read
    status, data_1, data_2 = message
    synth.message(status, data_1, data_2)
  end
  sleep_ms 1
end
```

`SPMS1.new` がオーディオ出力を、`SPMS1::MIDIIn.new` (または `UART.new`) が MIDI を始めます。**この 2 つがないと音が出ません**。スクリプトが止まった後も同じです。


## シンセを演奏する

`SPMS1.new` で、オーディオ出力を選んでシンセを始めます。

| | |
| :-- | :-- |
| `SPMS1.new` | UF2 ファイルの出力 |
| `SPMS1.new(audio: :i2s, data_pin: 9, bclk_pin: 10, mute_off_pin: 22)` | I2S。LRCLK は `bclk_pin` の次のピン |
| `SPMS1.new(audio: :pwm, pwm_l_pin: 28, pwm_r_pin: 27)` | PWM Audio |

- どちらの UF2 ファイルでも、両方の出力を選べます。ピンを省くと、上の番号になります
- `GPIO.new` などより先に呼んでください。すでに使っているピンは選べず、例外になります

メソッドは次のとおりです。シンセが鳴る MIDI チャンネル 1 に送ります。

- `note_on(note, velocity)`、`note_off(note)`、`control_change(number, value)`、`program_change(program)`、`pitch_bend(value)` (0 から 16383、中央は 8192)
- `nrpn(msb, lsb, value)`: パッチを変えます ([パッチ](./spms1_patching.ja.md) を参照)
- `message(status, data_1, data_2)`: `SPMS1::MIDIIn#read` で読んだ形のメッセージを送ります。-1 のデータと、省いたデータは送りません。`message(0xC0, 8, -1)` と `message(0xC0, 8)` は
  2 バイト (`C0 08`)、`message(0xF8)` は 1 バイトを送ります

シンセに空きがない間は待つので、メッセージは失われません。シンセは単音で、ベロシティは使いません (使う方法は「例」を参照)。


## MIDI を受け取る

`SPMS1::MIDIIn` は、USB MIDI と UART MIDI を、1 メッセージずつ `[status, data_1, data_2]` で受け取ります。メッセージがなければ `nil` です。`new` の後は、スクリプトがシンセに渡します。
スクリプトが終わった後は、直接シンセに届きます。

| メッセージ | `status & 0xF0` | `data_1` | `data_2` |
| :-- | :-- | :-- | :-- |
| ノートオフ | `0x80` | ノート | ベロシティ |
| ノートオン | `0x90` | ノート | **ベロシティ** (0 はノートオフ) |
| ポリフォニック・アフタータッチ | `0xA0` | ノート | 押す強さ |
| コントロール・チェンジ | `0xB0` | 番号 | 値 |
| プログラム・チェンジ | `0xC0` | プログラム | -1 |
| アフタータッチ | `0xD0` | 押す強さ | -1 |
| ピッチベンド | `0xE0` | 下位 7 ビット | 上位 7 ビット |

- メッセージは長くても 3 バイトです。プログラム・チェンジとアフタータッチは 2 バイト、クロックなどは 1 バイトです。配列はいつも 3 要素で、ないデータは -1 になります
- 鍵盤がステータスを省いて送っても (ランニングステータス)、いつもステータスの付いた形で読めます。メッセージの途中にクロックが挟まっても問題ありません
- `status & 0x0F` はチャンネルで、0 がチャンネル 1 です。全チャンネルのメッセージが読めます
- クロック、スタート、コンティニュー、ストップも読めます。`status` は `0xF8`、`0xFA`、`0xFB`、`0xFC` です
- **SysEx、NRPN と RPN (CC#6 と CC#98-101)、チャンネルモードメッセージ (CC#120-127、オールノートオフなど) は読めません**。直接シンセに届きます。エディタは SysEx と NRPN で音色を
  編集するので、どんなスクリプトが動いていてもエディタを使えるように、分けています

**`read` はこまめに、`nil` になるまで呼んでください**。間の sleep は短くします (`sleep_ms 1` から `10` くらい)。

- 読まないメッセージが 128 個たまると、次に読むまで MIDI 入力が待たされ、エディタからの操作も届きません
- UART MIDI は待たせることができないので、入りきらない分は失われます (上限の速さで届き続けると約 0.2 秒で)。音が鳴ったままになることがあります


## UART MIDI

`UART.new(baudrate: 31_250)` は、PicoRuby と同じように、UART MIDI を生のバイトで送受信します。

- `write(string)` で MIDI OUT にバイトを送ります。`read` は届いているバイトを返し、なければ `nil` です。`read(size)` はその数だけ返し、足りない間は `nil` です
- `baudrate` は 1200 から 115200 までで、PicoRuby と同じく、**省くと 9600** です。MIDI には `31_250` と書いてください
- SysEx や NRPN も含めて、すべてのバイトがそのまま届き、直接シンセに届くものはありません。メッセージへの区切りはスクリプトで行います。
  鍵盤は、前と同じステータスを省くことがあり (ランニングステータス)、メッセージの途中にクロックが挟まることもあります

どちらも UART MIDI を始めるので、たいていのスクリプトは片方で足ります。

| | USB MIDI の入力 | UART MIDI の入力 | UART MIDI の出力 |
| :-- | :-- | :-- | :-- |
| `SPMS1::MIDIIn` | `SPMS1::MIDIIn` へ | `SPMS1::MIDIIn` へ | なし |
| `UART` | 直接シンセへ | `UART` へ | `UART` から |
| 両方 | `SPMS1::MIDIIn` へ | `UART` へ | `UART` から |

- `SPMS1::MIDIIn` は、弾いたものを加工したり、何かを加えたりするスクリプトに使います。`UART` は、MIDI OUT に音源をつなぐときや、PicoRuby でも動かすスクリプトに使います
- ピンは GP4 (TX) と GP5 (RX) です。`SPMS1::MIDIIn.new(txd_pin: 12, rxd_pin: 13)` のように選べます。`UART.new` も同じです
- `SPMS1::MIDIIn.new` だけなら、速度は 31250 です。ピンと速度は両方で共通なので、`UART.new` の後の `SPMS1::MIDIIn.new` は、`UART.new` で決めたものを引き継ぎます
- どちらも使わないスクリプトでは、GP4 と GP5 が空きます。その間は、別のスクリプトを USB でしか送れません


## つまみ、ボタン、LED

名前は PicoRuby に合わせてあり、メソッドはその一部です。使っているピンは選べず、`ArgumentError` になります。

- `GPIO.new(18, GPIO::IN | GPIO::PULL_UP)`: `read`、`write(value)`、`high?`、`low?`。GP25 はボード上の LED です
- `ADC.new(26)` (GP26 から GP28): `read_raw` (0 から 4095)、`read` と `read_voltage` (0.0 から 3.3)
- `PWM.new(25, frequency: 1000, duty: 50)`: `frequency(value)`、`period_us(value)`、`duty(value)` (%)
- `I2C.new(unit: :RP2040_I2C1, frequency: 100_000, sda_pin: 6, scl_pin: 7)`: `write(address, bytes...)` と `read(address, size)`
    - `read(address, 1, register)` のように書くバイトを添えると、PicoRuby と同じく、間に STOP を入れずに続けて読みます (リピーテッドスタート)。STOP が必要かもしれない部品
      (Unit 8Angle など) では、`write` と `read` を別々に呼んでください
- `Machine.board_millis` と `Time.now`: 始まってからの時間です。ループで MIDI を読み続けながら、時間を待つときに使います


## 例

Script タブには、そのまま動く例があります。作りたいものに近い例から始めてください。

| 例 | 内容 | 参考になること |
| :-- | :-- | :-- |
| MIDI Through (the default) | MIDI をそのまま渡す。`TRANSPOSE` で移調もできる | 基本の形 |
| Phrase | フレーズを演奏する。鍵盤も一緒に弾ける | 自動で演奏する |
| Arpeggiator | 押さえた和音を 1 音ずつ演奏する | 押さえているノートを覚える |
| Knob, Button and LED | つまみでカットオフを動かし、ボタンで音を出す | `ADC` と `GPIO` |
| Glowing LED | フィルターをゆっくり動かし、LED もそれに合わせて光る | `PWM`、待つ間も MIDI を読む |
| 8Angle and ByteSwitch | 2 つのユニットを使う、8 ステップのシーケンサー | `I2C` |
| PRMC-1 (type-9) + SPMS-1 | [PRMC-1 (type-9)](https://github.com/risgk/midi_controller_prmc1/tree/main/prmc1_type9) を、SPMS-1 の音で鳴らす | 大きなスクリプト |

次の例は一部分だけです。上のいちばん短い例のループで、`synth.message(status, data_1, data_2)` と置き換えて使います。

ベロシティを Breath のシグナル (CC#2) にします。パッチでフィルターなどにつなぐと、強く弾いた音が明るくなります。

```ruby
synth.control_change(2, data_2) if (status & 0xF0) == 0x90 && data_2 > 0
synth.message(status, data_1, data_2)
```

MIDI チャンネル 2 だけでシンセを鳴らします。エディタの MIDI Channel は 1 のままにします。`read` で読めないもの (オールノートオフなど) のチャンネルは変わりません。

```ruby
if status < 0xF0
  next if (status & 0x0F) != 1  # チャンネル 2。ほかは捨てる
  status &= 0xF0                # チャンネル 1 に変える
end
synth.message(status, data_1, data_2)
```

MIDI OUT につないだ音源でも、同じノートを鳴らします。ループの前に `uart = UART.new(baudrate: 31_250)` と書きます。このとき、読めるのは USB MIDI だけになります。

```ruby
uart.write(status.chr + data_1.chr + data_2.chr) if (status & 0xE0) == 0x80
synth.message(status, data_1, data_2)
```


## 困ったとき

- **音が出ない**: `SPMS1.new` と `SPMS1::MIDIIn.new` (または `UART.new`) の両方を呼び、読んだメッセージを `synth.message` で渡しているかを確かめます。例外で止まったときは、"Check Device" に
  表示されます
- **エディタから実機を操作できない**: スクリプトが MIDI を読んでいないのかもしれません。電源を入れ直し、演奏する前に、別のスクリプトを送るか "Clear Device" をします
- **クラッシュした後**: 実機は、スクリプトなしで再起動します。止まれない処理が 10 秒続いたときも同じです。オーディオ出力と UART MIDI は始まりません。USB MIDI で、別のスクリプトを送るか
  "Clear Device" をします。そのままにすると、次に電源を入れたときに、同じスクリプトがまた動きます
- **メモリが足りない**: 実機でスクリプトが使えるメモリは 32 KB です。mruby/c の代わりに mruby でビルドすると 128 KB になり、使える Ruby の範囲も広がります
  ([開発](./spms1_development.ja.md#ruby-のスクリプト) を参照)
