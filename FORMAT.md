# SLStory 2 · 离线剧情格式

## 角色预览

角色预览直接读取现有分卷、普通章节或 AA 工程。它会遍历可达的选项分支和出场站位，不搜索对白正文。整章合并同一角色，每话最多计一次。未识别的二创角色保留在「其他角色」中。

可在外置 `resources.json` 的 `characters` 中为每个角色添加可选的 `castType`。取值为 `student`（学生）、`satellite`（卫星角色）、`npc` 或 `other`（其他角色）。普通剧本也可以在 `actors` 的角色条目中标注此字段。显式标注优先于内置分类。开启「显示 NPC」才能看到归类为 `npc` 的角色。

```json
{
  "characters": {
    "visitor": {"name": "访客", "castType": "npc"},
    "newcomer": {"name": "新同学", "castType": "satellite"}
  }
}
```

## 目录与加载

```text
Library/
  Resources/
    resources.json
    bg/  cast/  face/  rig/  music/  se/  voices/  popups/  ui/  momo/
  Official/
    序章.slstory
    Vol.1.slstory
    好感剧情.slstory
    活动剧情.slstory
  Fanmade/
    故事.slstory
    工程.aap2
    工程/
      manifest.json
      voices/
```

故事与资源分别更新。点顶部齿轮旁的导入按钮，选择整个 Library 可一次导入，之后只需导入新分卷或新增目录。分卷按文件名替换，同一分类和序号只能有一个文件。单独导入任意主线卷、好感或活动文件都可以播放。低配机器可以在首次导入前取消「导入动态立绘」，或省略 rig 目录。

资源保存为普通文件。支持 WebP、PNG、JPG、OGG、MP3、WAV、M4A 和界面 WOFF2，解码能力取决于终端。资源可以按子目录自动识别，也可在 resources.json 显式指定。分开的增量目录请使用不同的目录名。项目专用资源设置 scope 为工程名或故事文件的主文件名。同名项目文件和资源目录一起导入时，也会自动推断 scope。先加载全局资源，再加载项目资源。全局同名键请使用显式映射避免歧义。

```json
{
  "title": "自定义资源",
  "backgrounds": {"station": "bg/station.jpg"},
  "music": {"quiet": "music/quiet.ogg"},
  "sounds": {"bell": "se/bell.wav"},
  "voices": {"line_1": "voices/line_1.wav"},
  "popups": {"note": "popups/note.png"},
  "characters": {
    "A": {"name": "旅客", "image": "cast/A.webp",
          "faces": {"02": "face/smile.webp"}, "box": [-400,-1400,800,1400]}
  }
}
```

引用路径以资源目录为根，使用正斜杠。禁止绝对路径、上级目录、网络地址、数据 URL 与忽略大小写后的重名。faces 中的自定义图片为整张立绘。box 依次表示左上角 x、y、宽和高，建议高度约 1400。可用 effectNames 将背景效果 ID 映射到效果名，或用 effects 指定独立叠加图片。transitionNames 将转场 ID 映射到类型与时长数组。原版离线内容库另有 stage、emotions 和预采样 rig 数据，均属于外部资源。

## 作者输入

```json
{
  "version": 2,
  "kind": "fan",
  "title": "一封信",
  "reader": "我",
  "episodes": [{
    "title": "来信", "start": "a",
    "nodes": [
      {"id":"a","lines":[{"text":"门缝下有一封信。","mode":"caption","background":"station","music":"quiet"}],
       "options":[{"text":"打开","to":"b","default":true},{"text":"稍后再看","to":"c"}]},
      {"id":"b","lines":[{"speaker":"A","actors":[{"key":"A","slot":3,"face":"02","action":"jump","emote":"Music"}],"voice":"line_1","text":"是昨天的明信片！"}],"next":"c"},
      {"id":"c","lines":[{"text":"窗外天亮了。","music":""}]}
    ]
  }]
}
```

- kind 取 official 或 fan。新制官方故事与二创故事共用 episodes，每一话独立。reader 是回复时的名称。可选 project 供工程专属资源匹配。
- 每话从 start 进入。节点 id 是唯一非空字符串。先执行 lines，再走 next 或 options。省略两者即结束。选项含 text 和 to，至多一项 default 为 true。自动播放时跟随该项，无默认项就等待读者。允许有选择的回环，禁止无条件循环。
- 台词含 text，另可设 speaker、mode（dialogue、caption、place）、speed（instant、smooth）、background、music、sound、voice、popup、bgEffect、transition、actors、cues。背景和音乐省略时沿用上一行，空字符串清除。角色按整行快照提供，最多五人。transition 支持 blend、fade、fade_white、left、right、up、down、tiles、circle。
- 角色 key 为必填项。slot 从左至右 1 到 5。可设 face、from、index、order、lit、shape（sig、black、near）、enter（al、ar、a）、exit（dl、dr、d）、action（greeting、falldownl、falldownr、shake、stiff、jump、hophop）、effect、emote。
- 表情依次为 Angry、Chat、Dot、Exclaim、Heart、Music、Question、Respond、Shy、Surprise、Sweat、Twinkle、Upset、Think、Bulb、Sad、Sigh、Steam、Tear、Zzz。省略表示无表情。
- cues 为指令数组。示例为 `[["stm","[0,250]","serial","70","标题"],["wait",1600]]`。可用 wait、bgshake、zmc、st、stm、str、clearst、hidemenu、showmenu、hit、fx。镜头示例为 `["zmc","smooth","10,20",2100,450]`。中心原点，宽 2960。屏幕文字保持到 clearst。指纹指令为 `["fx","AronaTouch"]`。
- 字号、颜色和注音分别使用 `[size=80]文字[/size]`、`[FF6600]文字[-]` 和 `[ruby=注音]文字[/ruby]`。不执行 HTML。

## 磁盘布局

前四字节 ASCII SLS2，后四字节为小端 uint32 目录字节数 N。紧接 N 字节 UTF-8 JSON 目录，其后为逐块 gzip 压缩的 UTF-8 JSON。目录与每个解压后的块上限均为 32 MiB。目录中 blocks 的每个值为 [偏移, 压缩字节数, 原始字节数]，偏移从目录末尾开始。各块连续且不重叠，禁止尾随内容。没有文件表和媒体区。

普通目录保留 version、kind、title、reader 和 project。episodes 只存 title 和 key。第 i 话使用 episode/i 块，内容为 [入口下标, 节点数组]。节点按原顺序编译为 [lines, 下一节点下标, 选项数组]，无下一节点填 -1。选项为 [文本, 目标下标, 是否默认]。编译器在导出前解析 AA 的命令和枚举、检查图结构并将目标 ID 换成整数。导入仅解析目录，解压按话触发，小块最多缓存两个。

离线合集分卷使用 section（0 主线、1 好感、2 活动）、order、volumes、art。story/编号.json 块保存原有播放行，momo/编号.json 块保存聊天分支。art 仅含简介与资源键。新项目优先使用普通章节。SLS1 仅作为历史格式读取，原文件不被自动改写。
