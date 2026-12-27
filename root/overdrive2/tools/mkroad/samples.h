/* Curvature is local to the surface. Use a centred derivative at each of
 * three neighbouring samples, shortening the stencil at either endpoint. */
static void curvature(struct Edge *e){
  struct Sample *s=samples.v+e->first;
  for (int i=0;i<e->count;i++){
    V delta={0};
    int count=0;
    for (int j=i-1;j<=i+1;j++) if (j>=0 && j<e->count){
      int a=j>0 ? j-1 : j, b=j+1<e->count ? j+1 : j;
      V turn=sub(axis(s[b].ahead),axis(s[a].ahead));
      delta=add(delta,mul(turn,1./((b-a)*SAMPLE_M)));
      count++;
    }
    V up=axis(s[i].up),right=cross(axis(s[i].ahead),up);
    s[i].bend=round(dot(delta,right)*DIR_ONE/count);
    s[i].lift=round(dot(delta,up)*DIR_ONE/count);
  }
}

/* Display anonymous edges without indexing before the name table. */
static const char *edge_name(int i){
  int at=edges.v[i].name;
  return at<0 ? "-" : names.v+at;
}

/* Accommodate the last bit of fixed-point rounding at parallel directions. */
static double angle(V a,V b){
  return atan2(len(cross(a,b)),dot(a,b))*180/PI;
}

/* Is there an uncovered part of [a,b]? Earlier exits take precedence in
 * road_cross, so a wider parent may have a full-width fallback at a fork. */
static int uncovered(struct EdgeLink *links,int n,int a,int b){
  while (a<=b){
    int next=a;
    for (int i=0;i<n;i++)
      if (links[i].from<=a && links[i].to>=next) next=links[i].to+1;
    if (next==a) return 1;
    a=next;
  }
  return 0;
}

/* Match the departing origin with its shifted counterpart in the arriving
 * frame. Turning over the same ends reverses both ahead and right, never up. */
static void junction(Exit x){
  line=x.line;
  struct Edge *a=edges.v+x.edge;
  struct EdgeLink *links=a->link[x.end], l=links[x.slot];
  struct Edge *b=edges.v+l.edge;
  struct Sample *s=samples.v+a->first+x.end*(a->count-1);
  struct Sample *t=samples.v+b->first+l.into*(b->count-1);
  if (s->curl!=t->curl || (s->curl && l.shift))
    fail("link %s to %s: match the endpoint curl and join curved sections at zero shift",
         edge_name(x.edge),edge_name(l.edge));
  V f=axis(s->ahead),u=axis(s->up),v=axis(t->up);
  V next=mul(axis(t->ahead),l.turned?-1:1);
  double gap=len(sub(place(s),add(place(t),mul(cross(next,v),l.shift/(double)U))));
  double turn=angle(f,next),roll=angle(u,v);
  if (gap>.05 || turn>1 || roll>1)
    fail("link %s/%d to %s/%d: %.3f m gap, %.2f deg ahead, %.2f deg up (limits .05 m, 1 deg)",
         edge_name(x.edge),x.end,edge_name(l.edge),l.into,gap,turn,roll);
  int src=U/width_scale(a),dst=U/width_scale(b);
  int lo=-(l.turned?t->right:t->left)*dst-l.shift;
  int hi=(l.turned?t->left:t->right)*dst-l.shift;
  /* The kit writes widths to centimetres. Two independently rounded widths
   * and a shift can differ by just under two centimetres. */
  int eps=ceil(.02*U);
  /* A wide half-width rounds independently to the nearest eighth metre. */
  int src_eps=eps+src/2;
  eps+=dst/2;
  if (l.from < -s->left*src-src_eps || l.to>s->right*src+src_eps ||
      uncovered(links,x.slot,l.from,fmin(l.to,lo-eps-1)) ||
      uncovered(links,x.slot,fmax(l.from,hi+eps+1),l.to))
    fail("link %s to %s: interval %.2f..%.2f exceeds source %.2f..%.2f or shifted destination %.2f..%.2f m",
         edge_name(x.edge),edge_name(l.edge),l.from/(double)U,l.to/(double)U,
         -s->left*src/(double)U,s->right*src/(double)U,lo/(double)U,hi/(double)U);
}

/* There is no loop flag. Exempt a pitch change only if the road continues
 * through an inversion without an intervening level stretch. */
static int on_loop(struct Sample *s,int n,int i){
  for (int step=-1;step<=1;step+=2){
    for (int j=i+(step<0?-1:0);j>=0 && j<n;j+=step){
      if (s[j].up[2]<0) return 1;
      if (abs(s[j].ahead[2])<DIR_ONE/20) break;
    }
  }
  return 0;
}

/* Curvature for the game is smoothed. Report the unsmoothed minimum radius
 * as well, so a single sharp turn cannot disappear from a builder's report. */
static void roads(void){
  for (int j=0;j<edges.n;j++){
    struct Edge *e=edges.v+j;
    struct Sample *s=samples.v+e->first;
    double width=0,narrow=INFINITY,slope=0,bend=0;
    for (int i=0;i<e->count;i++){
      double w=(s[i].left+s[i].right)/(double)width_scale(e);
      width=fmax(width,w); narrow=fmin(narrow,w);
      V ahead=axis(s[i].ahead);
      slope=fmax(slope,asin(fmin(1,fabs(ahead.z)))*180/PI);
      if (!i) continue;
      line=sample_lines.v[e->first+i];
      if ((e->flags&EDGE_PIPE) && s[i].curl!=s[i-1].curl)
        fail("s: %s at %d m changes pipe radius, use a separate open transition",edge_name(j),i*SAMPLE_M);
      double turn=angle(ahead,axis(s[i-1].ahead));
      if (turn>12.01 && !on_loop(s,e->count,i))
        fail("s: %s at %d m turns %.2f deg from sample %d (limit 12 deg outside loops)",
             edge_name(j),i*SAMPLE_M,turn,i-1);
      bend=fmax(bend,turn);
    }
    curvature(e);
    printf("edge %s: %d m, minimum radius ",edge_name(j),(e->count-1)*SAMPLE_M);
    if (bend) printf("%.1f m",SAMPLE_M*180/(PI*bend));
    else printf("straight");
    printf(", steepest %.1f deg, width %.2f..%.2f m\n",slope,narrow,width);
  }
  for (int i=0;i<exits.n;i++) junction(exits.v[i]);
}
