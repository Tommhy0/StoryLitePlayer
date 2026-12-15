// Transient state is kept out of library.json. Reading history and preferences
// use independent keys so that selecting a volume does not mark an episode read.
static J completed=J::object();
static bool mapMode=false,inShelf=false,expanded=false,reverseOrder=false,customOnly=false,
 instantText=false,fadeBG=true,cameraFx=true,actions=true,answerFx=true,rigInstall=true,
 searchActive=false,showLog=false,mtFocus=false;
static int removeRoot=-1;
static bool showFolders=false;
static int order=0,originTab=0,part=0,chapter=0,chosen=-1,language=1,settingPage=0,memTarget=-1,castEpisodes=0;
static float sinceScroll=3,overlayScroll=0,overlayLimit=0,sideScroll=0,sideLimit=0,contentScroll=0,contentLimit=0;
static float savedLibrary=0,optionAge=0,switchAge=0,pressAge=0,releaseAge=10;
static string media[14],query,castHeading;
static vector<CastItem> people;
static future<vector<CastItem>> castTask;
static vector<int> matchingStudents;
static vector<string> studentSortKeys;
static string lastSearch;
static int lastOrder=-1;
static bool loadingCast=false;
static void openPanel(int);
static void resetSearch(){searchActive=false;query.clear();sideScroll=contentScroll=0;}
static void closePopup(){modal=0;slider=-1;overlayScroll=0;searchActive=false;dirty=true;}
static void stopCast(){
 if(castTask.valid()){try{castTask.get();}catch(...){}}
 loadingCast=false;
}
static bool mapped(){return tab==0&&mapMode&&!visible.empty()&&all_of(visible.begin(),visible.end(),[](int b){return db.books[b].volume;});}
static string lowercase(string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
static bool matchText(const string& s){return query.empty()||lowercase(s).find(lowercase(query))!=string::npos;}
static string episodeKey(int bi,int ep){
 auto& b=db.books[bi];return to_string(b.category)+"/"+b.key+"/"+b.episodes[ep].id;
}
static bool isRead(int bi,int ep){return completed.contains(episodeKey(bi,ep));}
static void selectAnswer(int n){
 if(choice<0&&n>=0&&n<(int)db.frame.choices.size()){choice=n;pickTime=0;dirty=true;}
}
static void headerView();
static void playView(float dt);
static void shelf();
static void options();
static void settingsPage();
static void castPage();
static void memPage();
static void searchKeyboard();
static void momo(bool chat);
static void resourcePage();
static void removeDialog();
static void readingMenu();
static void chapterView();
static void chapterCover(bool listMode);
static float chapterTop(int index){
 if(book<0)return 0;
 auto& chapters=db.books[book].chapters;
 float y=0;
 for(int j=0;j<index&&j<(int)chapters.size();++j)
  y+=chapters[j].count*77.f+(chapters[j].title.empty()?0.f:50.f);
 return y;
}
static void mapView();
static void touch();
static void refreshSelection(){
 chosen=tab==1&&!visible.empty()?visible.front():-1;chapter=0;mtFocus=false;
 resetSearch();
}