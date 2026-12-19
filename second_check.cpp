// Second, separately written search for 13 x 14 grids with >= 123 ones and no all-ones 4 x 4 block.
// Written by Claude as a check on enum_good_v4.cpp. It sets NO minimum row size.
// Build: g++ -O3 -march=native -o second_check second_check.cpp -lnauty     Run: ./second_check 13
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <array>
#include <string>
#include <unordered_set>
#include <algorithm>
#include <chrono>
#define MAXN 64
extern "C"{
#include <nauty/nauty.h>
}
using namespace std; typedef unsigned short u16; const int N=14;
static int T[14]={0,10,20,30,40,50,60,69,78,87,96,105,114,123};
typedef vector<u16> G;
static string canon(const G&M){int k=M.size(),n=k+N;graph g[MAXN],c[MAXN];int lab[MAXN],ptn[MAXN],orb[MAXN];static DEFAULTOPTIONS_GRAPH(o);statsblk st;o.getcanon=TRUE;o.defaultptn=FALSE;
 EMPTYGRAPH(g,1,n);for(int i=0;i<k;i++)for(int j=0;j<N;j++)if(M[i]>>j&1)ADDONEEDGE(g,i,k+j,1);
 for(int i=0;i<n;i++){lab[i]=i;ptn[i]=1;}ptn[k-1]=0;ptn[n-1]=0;densenauty(g,lab,ptn,orb,&o,&st,1,n,c);
 string s;s.reserve(2*k);for(int i=0;i<k;i++){unsigned v=0;for(int j=0;j<N;j++)if(ISELEMENT(GRAPHROW(c,i,1),k+j))v|=1u<<j;s.push_back(v&255);s.push_back(v>>8);}return s;}
int main(int ac,char**av){int K=atoi(av[1]);vector<G> L;for(int d=1;d<=14;d++)if(d>=T[1])L.push_back(G{(u16)((1<<d)-1)});
 for(int k=2;k<=K;k++){auto t0=chrono::steady_clock::now();unordered_set<string> seen;vector<G> R;int mx=0,mn=999;long ext=0;
  for(auto&M:L){ext++;int md=99,sum=0;for(u16 r:M){int d=__builtin_popcount(r);md=min(md,d);sum+=d;}
   vector<u16> tri;int q=M.size();for(int a=0;a<q;a++)for(int b=a+1;b<q;b++)for(int c=b+1;c<q;c++){u16 x=M[a]&M[b]&M[c];if(__builtin_popcount(x)>=4)tri.push_back(x);}
   sort(tri.begin(),tri.end());tri.erase(unique(tri.begin(),tri.end()),tri.end());
   for(int r=0;r<(1<<N);r++){int d=__builtin_popcount(r);if(d>md||sum+d<T[k])continue;bool ok=true;
    // among interchangeable columns use only left-packed choices
    for(int j=0;ok&&j<N;j++)if(r>>j&1)for(int i=0;i<j;i++)if(!(r>>i&1)){bool same=true;for(u16 x:M)if((x>>i&1)!=(x>>j&1)){same=false;break;}if(same){ok=false;break;}}
    if(!ok)continue;for(u16 x:tri)if(__builtin_popcount(x&r)>=4){ok=false;break;}if(!ok)continue;
    G Q=M;Q.push_back(r);if(seen.insert(canon(Q)).second){R.push_back(Q);mx=max(mx,sum+d);mn=min(mn,sum+d);}}}
  L.swap(R);if(k>=11&&L.size()<=5){for(auto&M:L){for(u16 r:M){for(int j=0;j<14;j++)putchar(48+(r>>j&1));putchar(10);}putchar(10);}}printf("rows %d: parents %ld grids %zu ones %d..%d  %.1fs\n",k,ext,L.size(),mn,mx,chrono::duration<double>(chrono::steady_clock::now()-t0).count());fflush(stdout);}
}
