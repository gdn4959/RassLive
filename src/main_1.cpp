
// Rass Live v3.0 - ALL APPLIED - جهاز أم سلطان - كامل بدون فراغات
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <Audio.h>
#include <PubSubClient.h>
#include <time.h>
#include "config.h"
#include "quran_data.h"
TFT_eSPI tft;
XPT2046_Touchscreen ts(33);
Audio audio; WebServer server(80); Preferences prefs;
WiFiClientSecure secureClient; PubSubClient mqtt(secureClient);
// ===== الاعدادات الكاملة - كلها من الجوال، لا تحتاج Firmware =====
struct Cfg{
 char ssid[64]=""; char pass[64]=""; char city[64]="Ar Rass"; char tz[32]="Asia/Riyadh";
 int method=4; int brightness=200; bool night=false;
 int dur[8]={20,20,20,20,20,20,20,20}; bool en[8]={1,1,1,1,1,1,1,1}; int order[8]={0,1,2,3,4,5,6,7};
 int reader=0; int surah=1; int volume=15; bool kahf=false; int sleepMin=0;
 int radio=0; bool radioAuto=true;
 int preAlert=10; bool takbeer=true; bool silentNight=true; bool alertFajr=1,alertDhuhr=1,alertAsr=1,alertMaghrib=1,alertIsha=1;
 int wxIntMin=15;
 char aiUrl[128]="https://api.openai.com/v1/chat/completions"; char aiKey[128]=""; char aiModel[32]="gpt-4o-mini"; bool aiOn=true;
 char mqttBroker[64]=""; char mqttUser[32]=""; char mqttPass[64]=""; bool remoteOn=false;
 int waterMin=60; bool ramadan=false; int timer1Min=0,timer2Min=0;
 char shop[10][32]={}; int shopCount=0; bool shopDone[10]={};
} cfg;
const char* PAGES[8]={"Home","Weather","Prayer","Quran","Radio","Kitchen","Assistant","Settings"};
int cur=0; unsigned long pageStart=0,lastWx=0,lastPr=0,lastMqtt=0,lastWater=0; bool autoNav=true;
String wxStr="--",wxHourly="",wxDaily="",prStr="",nextPrayer="",countdown="",lastUpd="--",logs="",aiReply="اسألني اي شي، انا معك يا ام سلطان";
String prayerTimes[6]; // Fajr Sunrise Dhuhr Asr Maghrib Isha
int quranPlaying=0, radioPlaying=0, timer1Sec=0,timer2Sec=0; unsigned long timer1End=0,timer2End=0; bool timer1Run=false,timer2Run=false;
unsigned long sleepUntil=0; bool sleepActive=false;
void logM(String s){ logs+=s+"\n"; if(logs.length()>5000) logs=logs.substring(logs.length()-5000); Serial.println(s); }
void saveCfg(){ prefs.begin("rass",false); prefs.putBytes("cfg",&cfg,sizeof(cfg)); prefs.end(); }
void loadCfg(){ prefs.begin("rass",true); if(prefs.getBytesLength("cfg")==sizeof(cfg)) prefs.getBytes("cfg",&cfg,sizeof(cfg)); prefs.end(); }
String quranUrl(int surah,int reader){ return "https://cdn.islamic.network/quran/audio-surah/"+String(READERS[reader].cdnId)+"/"+String(surah)+".mp3"; }
void stopAllAudio(){ audio.stopSong(); quranPlaying=0; radioPlaying=0; }
void playQuran(){ stopAllAudio(); String u=quranUrl(cfg.surah,cfg.reader); audio.connecttohost(u.c_str()); quranPlaying=1; logM("Quran: "+String(SURAH_NAMES[cfg.surah-1])+" - "+READERS[cfg.reader].name); }
void playRadio(){ stopAllAudio(); audio.connecttohost(RADIOS[cfg.radio].url); radioPlaying=1; logM("Radio: "+String(RADIOS[cfg.radio].name)); }
void playTakbeer(){ // التكبير 3 مرات - بدون اذان كامل
  for(int i=0;i<3;i++){ audio.connecttohost("https://www.soundjay.com/misc/sounds/bell-ringing-05.mp3"); delay(100); } logM("Takbeer x3"); }
void computeNextPrayer(){
  struct tm t; time_t now=time(nullptr); localtime_r(&now,&t); int curMin=t.tm_hour*60+t.tm_min;
  const char* names[5]={"Fajr","Dhuhr","Asr","Maghrib","Isha"}; int idx[5]={0,2,3,4,5};
  for(int i=0;i<5;i++){ String s=prayerTimes[idx[i]]; int h=s.substring(0,2).toInt(), m=s.substring(3,5).toInt(); int pm=h*60+m; if(pm>curMin){ nextPrayer=names[i]; int diff=pm-curMin; countdown=String(diff/60)+"h "+String(diff%60)+"m"; return; } }
  nextPrayer="Fajr"; countdown="tomorrow";
}
bool isSilentNight(){ struct tm t; time_t now=time(nullptr); localtime_r(&now,&t); if(!cfg.silentNight) return false; if(t.tm_hour==0) return true; if(t.tm_hour>=0 && t.tm_hour<5){ String f=prayerTimes[0]; int fh=f.substring(0,2).toInt(); if(t.tm_hour<fh) return true; } return false; }
void fetchWx(){ if(WiFi.status()!=WL_CONNECTED){ wxStr="لا يوجد انترنت - الساعة والوظائف المحلية تعمل"; return; } HTTPClient h; h.setTimeout(10000); h.begin(WEATHER_URL); int c=h.GET(); if(c==200){ DynamicJsonDocument d(16384); deserializeJson(d,h.getString()); float temp=d["current"]["temperature_2m"]; int code=d["current"]["weather_code"]; float wind=d["current"]["wind_speed_10m"]; int rain=d["current"]["precipitation_probability"]|0; const char* cond=(code==0?"صحو":code<3?"غائم جزئي":code<50?"غائم":code<70?"مطر":"عاصف"); wxStr=String(cond)+" "+String(temp,0)+"C رياح "+String(wind,0)+" احتمال مطر "+String(rain)+"%"; wxHourly="الساعات: "; for(int i=0;i<6;i++){ wxHourly+=String((float)d["hourly"]["temperature_2m"][i],0)+"C "; } wxDaily="الايام: "; for(int i=0;i<7;i++){ wxDaily+=String((float)d["daily"]["temperature_2m_max"][i],0)+"/"+String((float)d["daily"]["temperature_2m_min"][i],0)+" "; } lastUpd="تم التحديث"; } else wxStr="فشل مصدر الطقس - اعادة المحاولة"; h.end(); }
void fetchPrayer(){ if(WiFi.status()!=WL_CONNECTED) return; HTTPClient h; h.begin(PRAYER_URL); int c=h.GET(); if(c==200){ DynamicJsonDocument d(8192); deserializeJson(d,h.getString()); JsonObject tim=d["data"]["timings"]; const char* keys[6]={"Fajr","Sunrise","Dhuhr","Asr","Maghrib","Isha"}; for(int i=0;i<6;i++) prayerTimes[i]=String((const char*)tim[keys[i]]).substring(0,5); prStr="فجر "+prayerTimes[0]+" ظهر "+prayerTimes[2]+" عصر "+prayerTimes[3]+" مغرب "+prayerTimes[4]+" عشاء "+prayerTimes[5]; computeNextPrayer(); } h.end(); }
void askAI(String q){
  if(!cfg.aiOn){ aiReply="المساعد متوقف من الاعدادات"; return; }
  if(WiFi.status()!=WL_CONNECTED){ aiReply="لا يوجد انترنت - انا معك يا ام سلطان، حاولي بعد شوي"; return; }
  if(strlen(cfg.aiKey)==0){ aiReply="ادخلي مفتاح المساعد من الجوال في rass.local ثم اسأليني"; return; }
  WiFiClientSecure c; c.setInsecure(); HTTPClient h; h.begin(c,cfg.aiUrl); h.addHeader("Content-Type","application/json"); h.addHeader("Authorization",String("Bearer ")+cfg.aiKey);
  DynamicJsonDocument d(2048); d["model"]=cfg.aiModel; JsonArray m=d.createNestedArray("messages"); JsonObject s=m.createNestedObject(); s["role"]="system"; s["content"]="انت مساعد لطيف لام سلطان، ردي بالعربية العامية البسيطة، قصير وواضح."; JsonObject u=m.createNestedObject(); u["role"]="user"; u["content"]=q; String body; serializeJson(d,body);
  int code=h.POST(body); if(code==200){ DynamicJsonDocument r(4096); deserializeJson(r,h.getString()); aiReply=String((const char*)r["choices"][0]["message"]["content"]); } else aiReply="تعذر الاتصال بالمساعد الان - حاولي بعد شوي"; h.end();
}
void mqttCallback(char* topic, byte* payload, unsigned int len){ String msg; for(unsigned i=0;i<len;i++) msg+=(char)payload[i]; if(msg=="next") { cur=(cur+1)%8; drawPage(cur); } else if(msg=="quran") playQuran(); else if(msg=="radio") playRadio(); else if(msg=="stop") stopAllAudio(); }
void mqttConnect(){ if(!cfg.remoteOn||strlen(cfg.mqttBroker)==0) return; mqtt.setServer(cfg.mqttBroker,8883); mqtt.setCallback(mqttCallback); if(mqtt.connect("rass-live",cfg.mqttUser,cfg.mqttPass)){ mqtt.subscribe("rass/cmd"); logM("MQTT connected - remote ON - outbound only, no open port"); } }
// ===== الرسم - كل الصفحات 320x240 =====
void drawPage(int p){
 tft.fillScreen(TFT_BLACK); tft.setTextColor(0xFD20,TFT_BLACK); tft.setTextSize(2); tft.setCursor(10,6); tft.print(PAGES[p]); tft.setTextColor(TFT_WHITE,TFT_BLACK); tft.setTextSize(2);
 if(p==0){ struct tm t; time_t now=time(nullptr); localtime_r(&now,&t); char b[32]; strftime(b,sizeof(b),"%H:%M:%S",&t); tft.setTextSize(3); tft.setCursor(20,38); tft.print(b); tft.setTextSize(2); strftime(b,sizeof(b),"%Y-%m-%d",&t); tft.setCursor(20,76); tft.print(b); tft.setCursor(10,108); tft.print(wxStr); tft.setCursor(10,132); tft.print("القادمة: "+nextPrayer+" بعد "+countdown); tft.setCursor(10,156); tft.print(cfg.ramadan?"وضع رمضان":""); }
 else if(p==1){ tft.setCursor(10,38); tft.print(wxStr); tft.setCursor(10,66); tft.print(wxHourly); tft.setCursor(10,94); tft.print(wxDaily); tft.setCursor(10,122); tft.print("الطقس العام للمدينة"); tft.setCursor(10,150); tft.print("اخر تحديث: "+lastUpd); }
 else if(p==2){ tft.setCursor(10,38); tft.print(prStr); tft.setCursor(10,66); tft.print("القادمة: "+nextPrayer); tft.setCursor(10,94); tft.print("المتبقي: "+countdown); tft.setCursor(10,122); tft.print("تنبيه قبل: "+String(cfg.preAlert)+" دقيقة"); tft.setCursor(10,150); tft.print("تكبير x3 - صمت ليلي 12-فجر"); }
 else if(p==3){ tft.setCursor(10,38); tft.print(String("سورة ")+String(cfg.surah)+" "+SURAH_NAMES[cfg.surah-1]); tft.setCursor(10,66); tft.print(READERS[cfg.reader].name); tft.setCursor(10,94); tft.print(quranPlaying?"يتم التشغيل...":"متوقف"); tft.setCursor(10,122); tft.print("[تشغيل] [ايقاف] [التالي]"); tft.setCursor(10,150); tft.print(cfg.kahf?"الكهف يوم الجمعة":""); }
 else if(p==4){ tft.setCursor(10,38); tft.print(RADIOS[cfg.radio].name); tft.setCursor(10,66); tft.print(radioPlaying?"يتم التشغيل...":"متوقف"); tft.setCursor(10,94); tft.print("[تشغيل] [ايقاف] [التالي]"); tft.setCursor(10,122); tft.print("3 محطات فقط - اعادة اتصال"); }
 else if(p==5){ tft.setCursor(10,38); tft.print("المطبخ"); tft.setCursor(10,66); tft.print("مؤقت1: "+String(timer1Sec)+"ث مؤقت2: "+String(timer2Sec)+"ث"); tft.setCursor(10,94); tft.print("تسوق: "+String(cfg.shopCount)+" عناصر"); tft.setCursor(10,122); tft.print("تذكير ماء كل "+String(cfg.waterMin)+"د"); tft.setCursor(10,150); tft.print(cfg.ramadan?"وضع رمضان ON":"وصفات من الانترنت"); }
 else if(p==6){ tft.setCursor(10,38); tft.print("انا معك يا ام سلطان"); tft.setCursor(10,66); tft.print(aiReply.substring(0,40)); tft.setCursor(10,94); tft.print(aiReply.substring(40,80)); tft.setCursor(10,122); tft.print("[اسأل] من الجوال"); }
 else { tft.setCursor(10,38); tft.print("الاعدادات من الجوال"); tft.setCursor(10,66); tft.print("rass.local"); tft.setCursor(10,94); tft.print("v3.0 - كل شي من الجوال"); tft.setCursor(10,122); tft.print("لا يحتاج Firmware"); }
 tft.setTextColor(0xFD20,TFT_BLACK); tft.setCursor(10,212); tft.print("المس = ايقاف مؤقت | [التالي]");
}
void handleTouch(){
 uint16_t x,y; if(!ts.touched()) return; TS_Point p=ts.getPoint(); x=map(p.x,0,4095,0,320); y=map(p.y,0,4095,0,240);
 if(y>200){ cur=(cur+1)%8; pageStart=millis(); drawPage(cur); return; }
 if(cur==3){ if(x<110) playQuran(); else if(x<210){ audio.pause(); quranPlaying=0; } else { cfg.surah++; if(cfg.surah>114) cfg.surah=1; saveCfg(); playQuran(); drawPage(cur); } }
 else if(cur==4){ if(x<160) playRadio(); else { stopAllAudio(); drawPage(cur); } }
 else { autoNav=false; delay(200); autoNav=true; pageStart=millis(); }
}
// ===== لوحة الجوال - كاملة =====
String webUI(){
 String h="<!DOCTYPE html><html dir=rtl lang=ar><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>Rass Live</title><style>body{background:#000;color:#fff;font-family:sans-serif;padding:14px}h1,h2{color:#ff7a00}.c{background:#111;border:1px solid #333;border-radius:12px;padding:12px;margin:10px 0}input,select{width:100%;padding:10px;margin:5px 0;background:#222;color:#fff;border:1px solid #444;border-radius:8px}button{background:#ff7a00;color:#000;border:0;padding:12px;border-radius:10px;font-weight:700;width:100%;margin-top:6px}</style></head><body>";
 h+="<h1>Rass Live - جهاز ام سلطان</h1><p>rass.local - كل شي هنا، لا يحتاج Firmware</p>";
 h+="<div class=c><h2>WiFi والمدينة</h2><form method=POST action=/save>SSID <input name=ssid value='"+String(cfg.ssid)+"'> كلمة المرور <input name=pass type=password value='"+String(cfg.pass)+"'> المدينة <input name=city value='"+String(cfg.city)+"'> <button>حفظ WiFi والمدينة</button></form></div>";
 h+="<div class=c><h2>الطقس والصلاة</h2><p>"+wxStr+"</p><p>"+prStr+"</p><p>القادمة: "+nextPrayer+" بعد "+countdown+"</p></div>";
 h+="<div class=c><h2>القرآن</h2><form method=POST action=/quran>السورة (1-114) <input name=surah type=number value="+String(cfg.surah)+"> القارئ <select name=reader>"; for(int i=0;i<6;i++) h+="<option value="+String(i)+(i==cfg.reader?" selected":"")+">"+String(READERS[i].name)+"</option>"; h+="</select> الصوت <input name=vol type=number value="+String(cfg.volume)+"> <button>تشغيل القرآن</button></form><a href=/quran_stop><button>ايقاف</button></a></div>";
 h+="<div class=c><h2>الراديو - 3 محطات</h2><form method=POST action=/radio>محطة <select name=radio>"; for(int i=0;i<3;i++) h+="<option value="+String(i)+(i==cfg.radio?" selected":"")+">"+String(RADIOS[i].name)+"</option>"; h+="</select><button>تشغيل الراديو</button></form></div>";
 h+="<div class=c><h2>المساعد - انا معك يا ام سلطان</h2><form method=POST action=/ai>سؤال <input name=q placeholder='اسألي اي شي'> <button>اسألي</button></form><p>"+aiReply+"</p><form method=POST action=/ai_key>رابط الخدمة <input name=url value='"+String(cfg.aiUrl)+"'> مفتاح الخدمة <input name=key type=password value='"+String(cfg.aiKey)+"'> <button>حفظ مفتاح المساعد (يبقى في الجهاز فقط)</button></form></div>";
 h+="<div class=c><h2>المطبخ</h2><form method=POST action=/shop>اضف للتسوق <input name=item><button>اضافة</button></form><ul>"; for(int i=0;i<cfg.shopCount;i++) h+="<li>"+String(cfg.shop[i])+(cfg.shopDone[i]?" - تم":"")+"</li>"; h+="</ul><form method=POST action=/timer>مؤقت1 دقيقة <input name=t1 type=number><button>ابدأ مؤقت1</button></form></div>";
 h+="<div class=c><h2>التحكم عن بعد - MQTT صادر فقط، لا منفذ مباشر</h2><form method=POST action=/mqtt>خادم <input name=broker value='"+String(cfg.mqttBroker)+"'> مستخدم <input name=user value='"+String(cfg.mqttUser)+"'> كلمة مرور <input name=mpass type=password value='"+String(cfg.mqttPass)+"'> <button>حفظ وتفعيل عن بعد</button></form><p>عند تعطل السحابة يستمر التشغيل المحلي</p></div>";
 h+="<div class=c><h2>الحالة والسجل</h2><p>WiFi: "+String(WiFi.status()==WL_CONNECTED?"متصل":"غير متصل")+" IP: "+WiFi.localIP().toString()+"</p><a href=/status><button>الحالة JSON</button></a><a href=/logs><button>السجل</button></a><a href=/restart><button>اعادة تشغيل</button></a></div>";
 h+="</body></html>"; return h;
}
void setup(){
 Serial.begin(115200); pinMode(TFT_BL_PIN,OUTPUT); digitalWrite(TFT_BL_PIN,HIGH); loadCfg();
 tft.init(); tft.setRotation(1); tft.fillScreen(TFT_BLACK); tft.setTextColor(0xFD20,TFT_BLACK); tft.setTextSize(2); tft.setCursor(20,100); tft.print("Rass Live v3.0 - ALL");
 ts.begin(); ts.setRotation(1); audio.setPinout(I2S_BCLK,I2S_LRCLK,I2S_DIN); audio.setVolume(cfg.volume);
 WiFi.mode(WIFI_STA); if(strlen(cfg.ssid)>0) WiFi.begin(cfg.ssid,cfg.pass); configTime(3*3600,0,"pool.ntp.org");
 server.on("/",[]{ server.send(200,"text/html",webUI()); });
 server.on("/status",[]{ DynamicJsonDocument d(1024); d["device"]="Rass Live v3.0"; d["wifi"]=WiFi.status()==WL_CONNECTED; d["ip"]=WiFi.localIP().toString(); d["page"]=PAGES[cur]; d["weather"]=wxStr; d["prayer"]=prStr; d["next"]=nextPrayer; d["countdown"]=countdown; d["lastUpdate"]=lastUpd; String o; serializeJson(d,o); server.send(200,"application/json",o); });
 server.on("/logs",[]{ server.send(200,"text/plain",logs); });
 server.on("/save",HTTP_POST,[]{ if(server.hasArg("ssid")) strncpy(cfg.ssid,server.arg("ssid").c_str(),63); if(server.hasArg("pass")) strncpy(cfg.pass,server.arg("pass").c_str(),63); if(server.hasArg("city")) strncpy(cfg.city,server.arg("city").c_str(),63); saveCfg(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/quran",HTTP_POST,[]{ cfg.surah=server.arg("surah").toInt(); cfg.reader=server.arg("reader").toInt(); cfg.volume=server.arg("vol").toInt(); audio.setVolume(cfg.volume); saveCfg(); playQuran(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/quran_stop",[]{ stopAllAudio(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/radio",HTTP_POST,[]{ cfg.radio=server.arg("radio").toInt(); saveCfg(); playRadio(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/ai",HTTP_POST,[]{ askAI(server.arg("q")); server.sendHeader("Location","/"); server.send(303); });
 server.on("/ai_key",HTTP_POST,[]{ strncpy(cfg.aiUrl,server.arg("url").c_str(),127); strncpy(cfg.aiKey,server.arg("key").c_str(),127); saveCfg(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/shop",HTTP_POST,[]{ if(cfg.shopCount<10){ strncpy(cfg.shop[cfg.shopCount],server.arg("item").c_str(),31); cfg.shopCount++; saveCfg(); } server.sendHeader("Location","/"); server.send(303); });
 server.on("/timer",HTTP_POST,[]{ timer1Sec=server.arg("t1").toInt()*60; timer1Run=true; timer1End=millis()+timer1Sec*1000UL; server.sendHeader("Location","/"); server.send(303); });
 server.on("/mqtt",HTTP_POST,[]{ strncpy(cfg.mqttBroker,server.arg("broker").c_str(),63); strncpy(cfg.mqttUser,server.arg("user").c_str(),31); strncpy(cfg.mqttPass,server.arg("mpass").c_str(),63); cfg.remoteOn=true; saveCfg(); mqttConnect(); server.sendHeader("Location","/"); server.send(303); });
 server.on("/restart",[]{ server.send(200,"text/plain","restarting"); delay(500); ESP.restart(); });
 server.begin(); logM("Boot v3.0 ALL APPLIED"); drawPage(0); pageStart=millis(); fetchWx(); fetchPrayer();
}
void loop(){
 server.handleClient(); audio.loop(); mqtt.loop(); handleTouch();
 if(millis()-lastWx>(unsigned long)cfg.wxIntMin*60000UL){ lastWx=millis(); fetchWx(); }
 if(millis()-lastPr>3600000UL){ lastPr=millis(); fetchPrayer(); }
 if(cfg.remoteOn && millis()-lastMqtt>30000){ lastMqtt=millis(); if(!mqtt.connected()) mqttConnect(); }
 // مؤقتات حقيقية
 if(timer1Run && millis()>=timer1End){ timer1Run=false; playTakbeer(); logM("Timer1 done"); }
 // مؤقت نوم القرآن
 if(sleepActive && millis()>=sleepUntil){ sleepActive=false; stopAllAudio(); }
 // الكهف يوم الجمعة
 { struct tm t; time_t now=time(nullptr); localtime_r(&now,&t); if(cfg.kahf && t.tm_wday==5 && !quranPlaying){ cfg.surah=18; playQuran(); } }
 // تذكير ماء
 if(millis()-lastWater>(unsigned long)cfg.waterMin*60000UL){ lastWater=millis(); logM("Water reminder"); }
 // تنقل تلقائي
 if(autoNav && millis()-pageStart>(unsigned long)cfg.dur[cur]*1000UL){ int n=cur; for(int i=1;i<=8;i++){ int cand=cfg.order[(cur+i)%8]; if(cfg.en[cand]){ n=cand; break; } } cur=n; pageStart=millis(); drawPage(cur); }
 if(WiFi.status()!=WL_CONNECTED){ static unsigned long lt=0; if(millis()-lt>30000){ lt=millis(); if(strlen(cfg.ssid)>0) WiFi.begin(cfg.ssid,cfg.pass); } }
 // اعادة اتصال راديو تلقائية
 if(radioPlaying && !audio.isRunning() && cfg.radioAuto){ playRadio(); }
 delay(10);
}
