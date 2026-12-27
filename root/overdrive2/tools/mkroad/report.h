/* Count each group around the whole compass for storage and renderer
 * capacity checks. Only a real camera in cost.py can measure a view. */
static void report_groups(void){
  int lost_near=0,lost_poor=0,close=0,most=0,lamps_max=0;
  if (visibility_metres) printf("scenery range: %d m beyond the road envelope\n",visibility_metres);
  printf("detail range: %d m from the nearest group sample, plus the driveable foreground\n",rich_range());
  printf("groups in all directions before camera culling (scenery limits %d near, %d poor, plus things)\n",
         NEAR_LIMIT,POOR_LIMIT);
  for (int i=0;i<groups.n;i++){
    struct Group g=groups.v[i];
    Stretch t=stretches.v[i];
    int near=g.count-g.poor,nc=0,nf=0,nl=0;
    for (int k=0;k<g.count;k++){
      struct Chunk c=chunks.v[see.v[g.first+k]];
      int far=k>=near;
      nc+=far ? c.poor_corners : c.corners;
      nf+=far ? c.poor_faces : c.faces;
      nl+=c.lamps;
    }
    if (g.count>most) most=g.count;
    if (nl>lamps_max) lamps_max=nl;
    printf("  %s %d m: %d near + %d poor, %d corners, %d faces, %d lamps\n",
           edge_name(t.edge),t.begin*SAMPLE_M,near,g.poor,nc,nf,nl);
    close+=t.close_drops;
    lost_near+=t.dropped[0]; lost_poor+=t.dropped[1];
    if (t.dropped[0] || t.dropped[1])
      fprintf(stderr,"%s:%d: %s %d m: dropped %d near, %d poor at caps %d/%d (%d within %d m)\n",
              source,sample_lines.v[edges.v[t.edge].first+t.begin],edge_name(t.edge),t.begin*SAMPLE_M,
              t.dropped[0],t.dropped[1],NEAR_LIMIT,POOR_LIMIT,t.close_drops,PROTECTED_METRES);
  }
  printf("group entries omitted at visibility caps: %d near + %d poor = %d across %d groups\n",
         lost_near,lost_poor,lost_near+lost_poor,groups.n);
  printf("omitted within %d m of group bounds: %d\n",PROTECTED_METRES,close);
  printf("group maxima before culling: %d chunks, %d lamps. Measure view budgets with tools/mkroad/cost.py\n",
         most,lamps_max);
}

/* A separate audit process can also request full-size cut-out masks.
 * Match picture_at in texture.c. Missing pictures stay opaque. */
static unsigned char *mask[TEXTURES_MAX];
static int mask_size[TEXTURES_MAX];
#define DTEX_PAGE 4096L
/* Check the directory in every build. Only the audit needs pixel data. */
static void pictures(int audit_masks){
  if (!tex.n) return;
  const char *path="data/pictures.tex";
  FILE *f=fopen(path,"rb");
  int h[4],entry[8],found[TEXTURES_MAX]={0};
  int loaded=f!=NULL;
  if (!f) fprintf(stderr,"%s: %s (pictures unverified)\n",path,strerror(errno));
  else {
    if (fread(h,sizeof h,1,f)!=1 || h[0]!=0x58455444 || h[2]<0)
      fail("%s: expected DTEX header with nonnegative picture count",path);
    for (int i=0;i<h[2];i++){
      if (fseek(f,sizeof h+i*sizeof entry,SEEK_SET) || fread(entry,sizeof entry,1,f)!=1 ||
          entry[0]<0 || fseek(f,entry[0],SEEK_SET))
        fail("%s: invalid directory entry %d",path,i);
      int k;
      for (k=0;k<(int)sizeof buffer;k++){
        int c=fgetc(f);
        if (c==EOF) fail("%s: truncated picture name at entry %d",path,i);
        buffer[k]=c;
        if (!c) break;
      }
      if (k==sizeof buffer) fail("%s: name at entry %d exceeds %zu bytes",path,i,sizeof buffer);
      for (int j=0;j<tex.n;j++) if (!strcmp(buffer,names.v+tex.v[j])) {
        found[j]=1;
        if (!audit_masks || (entry[1]!=6 && entry[1]!=7)) continue;
        int size=1<<entry[1];
        long page=entry[4]+(size==128?2:1)*DTEX_PAGE;
        mask[j]=malloc(size*size);
        if (!mask[j] || entry[4]<0 || fseek(f,page,SEEK_SET) || fread(mask[j],size*size,1,f)!=1)
          fail("%s: cannot read %dx%d mask for %s",path,size,size,buffer);
        mask_size[j]=size;
      }
    }
    fclose(f);
  }
  /* The live projector page is supplied by texture.c outside DTEX. */
  for (int i=0;i<tex.n;i++) if (!found[i] && strcmp(names.v+tex.v[i],"film"))
    fprintf(stderr,"%s:%d: tex '%s' %s %s\n",source,tex_lines.v[i],names.v+tex.v[i],
            loaded?"missing from":"unverified without",path);
}

/* Wall time includes waiting for the other compiler workers. */
static double seconds(void){
  struct timespec t;
  timespec_get(&t,TIME_UTC);
  return t.tv_sec+t.tv_nsec*1e-9;
}
