'use strict';
// Local identity hints for older packs that have no castType. Name, optional
// MomoTalk portrait key (0 if absent), then equivalent portrait identifiers.
// No dialogue, episode lists, media or network access.
const CastRoster=`
阿露 10000 aru aru_newyear ch0240
艾米 10001 ch0219 eimi
晴奈 10002 ch0191 ch0193 haruna
日富美 10003 ch0058 hihumi np0005 np0006
日奈 10004 ch0063 ch0230 hina np0009 np0017
星野 10005 ch0241 ch0258 ch0258_01 ch0258_02 hoshino hoshino_swimsuit np0045 np0063 np0167 np0173 np0204
伊织 10006 ch0064 iori
真纪 10007 ch0235 maki np0050
妮禄 10008 ch0101 ch0280 neru np0088 np0089
泉 10009 ch0197 izumi np0051
白子 10010 ch0188 np0046 np0064 np0124 np0172 shiroko
瞬 10011 ch0066 shun
堇 10012 sumire
鹤城 10013 ch0060 np0058 tsurugi
泉奈 10014 ch0179 izuna np0052
爱丽丝 10015 aris ch0200
绿 10016 ch0202 midori
切里诺 10017 ch0164 cherino
柚子 10018 ch0203 np0126 yuzu
梓 10019 azusa np0002 np0020
小春 10020 ch0205 koharu np0007 np0008
花凛 10027 ch0100 ch0282 karin np0082
明日奈 10028 asuna ch0098 ch0281 np0081
夏 10029 ch0155 np0057
千夏 10030 ch0163 chinatsu
睦月 10032 mutsuki mutsuki_newyear
若藻 10033 ch0175 np0014 wakamo
弥守 10034 ch0183 mimori
忧 10035 ch0169 ch0204
日向 10036 ch0210 hinata
玛丽娜 10037 ch0270 marina
宫子 10038 ch0215 miyako np0070
美游 10039 ch0145 ch0218
月咏 10040 ch0114 np0056
美咲 10041 misaki
亚津子 10042 atsuko ch0267 np0021 np0077
野宫 10044 ch0092 nonomi np0044 np0067 np0171 np0195
千世 10047 ch0178 chise np0055
纱织 10048 ch0266 np0012 np0103 saori
和纱 10049 ch0250 kazusa
心奈 10050 ch0137
歌原 10051 ch0182 utaha
诺亚 10052 ch0095 ch0285 np0043
优香 10053 ch0184 ch0284 np0109 yuuka
玛丽 10054 ch0186 ch0273 mari
时雨 10055 ch0123 shigure
芹娜 10056 ch0194 np0075 serina
美弥 10058 ch0152 ch0275
未花 10059 ch0069 ch0294 np0010 np0041 np0100 np0102
惠 10060 ch0088
樱子 10061 ch0274 np0090 sakurako
时 10062 ch0187 ch0211 np0078 np0079 np0080 np0123
小雪 10063 ch0198
佳代子 10064 ch0086 ch0239 kayoko np0118
果穗 10065 ch0107
玲纱 10068 ch0167
留美 10069 ch0135
南 10070 ch0138
咲 10072 ch0144 ch0217 np0072
花子 10074 ch0209 hanako np0001 np0003 np0004 np0110 np0151
梅露 10075 ch0124 ch0125
小鸟 10076 ch0185 kotori np0069
一花 10077 ch0071
霞 10078 ch0089
御坂美琴 10079 ch9998 np0168
食蜂操祈 10080 ch9997 np0169
紫 10081 ch0161 np0147 np0148
莲华 10082 ch0224
桔梗 10083 ch0225
小玉 10084 ch0232 kotama
晴 10085 ch0233 hare
亚子 10087 ako ch0231 np0059 np0111
海夏 10090 ch0110
好美 10092 ch0220 yoshimi
绮良 10093 kirara
桃井 10094 ch0201 momoi
叶渚 10096 ch0170 ch0260
萌绘 10097 ch0216 moe np0071 np0073
白子＊恐怖 10100 ch0199 ch0263 np0125
日和 10102 ch0269 hiyori
丽情 10104 reizyo
千明 10107 ch0238
圣娅 10110 ch0070
濑名 10113 ch0081 ch0082
朱莉 10114 ch0286 juri
茜 13000 akane ch0099
明里 13002 akari ch0196 np0068
莲见 13003 ch0190 hasumi
纯子 13007 ch0192 np0049 zunko
芹香 13008 ch0189 np0047 np0065 np0175 serika serika_newyear
椿 13009 ch0255 tusbaki
桐乃 13012 ch0262 kirino
红叶 13013 momiji
遥香 16000 ch0087 haruka
铃美 16003 suzumi
菲娜 16004 pina
智惠 16007 ch0271 tomoe
吹雪 16008 ch0141 ch0261
满 16009 ch0113
响 16010 ch0181 hibiki
伊吹 16014 ch0077
爱莉 16015 airi ch0251
纱绫 20002 saya saya_casual
真白 20003 ch0061 mashiro np0062
初音未来 20007 ch9999
和香 20010 ch0165 nodoka
千寻 20013 ch0160
枫 20015 kaede np0054
伊吕波 20016 ch0156
日鞠 20020 ch0159 np0112 np0161
花江 20021 ch0195 hanae
枫香 20022 ch0177 fuuka
渚 20024 nagisa
实梨 20026 ch0214
真琴 20033 ch0079
妃咲 20039 ch0139
皋月 20040 ch0080
莉音 20041 ch0158
绫音 23005 ayane ch0176 np0048 np0108 np0174
静子 23006 ch0180 np0053 shizuko
志美子 26004 shimiko
佐天泪子 26011 ch9996 np0170
名草 0 ch0222 np0162
橘光 0 ch0242
橘望 0 ch0243
尼娅 0 ch0109
凛 - rin np0097
桃可 - momoka np0098
步 - np0013 np0099
葵 - np0032
花耶 - np0015
联邦学生会长 - np0040
灰音 - np0033
空 - sora
诗音 - shinon
麻衣 - mai
绘里香 - erika
梦 - ch0157 np0166
雪乃 - ch0171
仁子 - ch0172
胡桃 - ch0173 np0140
御伽 - ch0174 np0141
良舞 - ch0166
八云 - ch0228
贵音 - ch0229
虞美人 - ch0226
周防 - ch0244
木乃香 - ch0264
葛叶 - np0038
慈爱的怪盗 - ch0212
菖蒲 -
音羽 -
蓟 -
昴 -
迈亚 -
棕榈 - ch0227
新 - ch0236
䌷 -
白兔 - ch0162
诫 - ch0213
妮可 - np0139
阿洛娜 . arona
普拉娜 . np0035
黑服 . blacksuit np0113
巨匠 . maestro np0114
笛卡尔 . np0031 np0142
戈尔孔达 . np0011
贝缇丽彩 . np0029
弗朗西斯 . np0115
`.trim();
if(typeof module!=='undefined')module.exports=CastRoster;
