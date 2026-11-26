#include "coach/dock.h"
#include <cstdio>
using namespace coach::coach;
static int fails=0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL line %d: %s\n",__LINE__,#c); ++fails; } }while(0)
static int leaves(Dock& d){ int n=0; d.ForEachLeaf([&](DockNode&){++n;}); return n; }
int main(){
  Dock d;
  int list = d.Open(PanelKind::Sessions);
  DockNode* right = d.Split(d.root(), Side::Right);        // [list | empty]
  CHECK(leaves(d)==2 && right);
  d.Focus(right);
  int s1 = d.Open(PanelKind::Session, 11);
  int s2 = d.Open(PanelKind::Session, 12);                  // both tabs in right leaf
  CHECK(d.LeafOf(s1)==right && d.LeafOf(s2)==right && right->active==s2);
  CHECK(d.Open(PanelKind::Session, 11)==s1 && right->active==s1);   // re-open focuses, no duplicate
  CHECK(d.PanelCount()==3);
  d.Move(s2, right, Side::Bottom);                            // split s2 below s1
  CHECK(leaves(d)==3);
  CHECK(d.LeafOf(s1)!=d.LeafOf(s2));
  DockNode* bottom = d.LeafOf(s2);
  d.Move(s2, d.LeafOf(list), Side::Center);                   // move tab into the list leaf; bottom leaf collapses
  CHECK(leaves(d)==2 && d.LeafOf(s2)==d.LeafOf(list));
  (void)bottom;
  // save / load round trip
  auto j = d.Save(); Dock e; CHECK(e.Load(j)); CHECK(leaves(e)==2 && e.PanelCount()==3);
  CHECK(e.FindPanel(PanelKind::Session,12)!=0 && e.FindPanel(PanelKind::Sessions)!=0);
  // closing the last tab of a leaf collapses it; closing everything leaves one empty leaf
  e.Close(e.FindPanel(PanelKind::Session,11)); CHECK(leaves(e)==1);
  e.Close(e.FindPanel(PanelKind::Session,12)); e.Close(e.FindPanel(PanelKind::Sessions));
  CHECK(leaves(e)==1 && e.PanelCount()==0 && e.root()->leaf);
  // dropping a lone tab on its own edge is a no-op
  Dock f; int a = f.Open(PanelKind::Settings); f.Move(a, f.root(), Side::Left); CHECK(leaves(f)==1);
  // reorder inside a strip
  Dock g; int p1=g.Open(PanelKind::Sessions), p2=g.Open(PanelKind::Settings), p3=g.Open(PanelKind::Session,5);
  g.Move(p3, g.root(), Side::Center, 0); CHECK(g.root()->tabs[0]==p3 && g.root()->tabs.size()==3); (void)p1;(void)p2;
  // corrupt layouts never crash
  Dock h; CHECK(!h.Load(nlohmann::json::parse("{\"root\":{\"leaf\":false}}"))); CHECK(leaves(h)==1);
  CHECK(!h.Load(nlohmann::json::parse("[1,2]")));
  std::printf("%s\n", fails? "FAILED":"dock: all passed"); return fails;
}
