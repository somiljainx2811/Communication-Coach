#include "coach/schemas.h"
#include <cstdio>
int main(){ int bad=0; auto chk=[&](const char* n, std::string s){ auto j=nlohmann::json::parse(s,nullptr,false); if(j.is_discarded()){std::printf("INVALID %s\n",n);++bad;} else std::printf("ok %-10s title=%s\n", n, j.value("title","?").c_str()); };
 chk("phrase",coach::coach::schema::Phrase()); chk("chat",coach::coach::schema::ChatReply()); chk("scene",coach::coach::schema::SceneTurn({"Anna","小雨"})); chk("lesson",coach::coach::schema::Lesson());
 chk("quiz",coach::coach::schema::QuizSet()); chk("answer",coach::coach::schema::Answer()); chk("review",coach::coach::schema::Review()); chk("casting",coach::coach::schema::Casting(3)); return bad; }
