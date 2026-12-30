/*
 * CHRVIEW2.C - Cheersoft Fileviewer 2.0b for Worldgroup DOS.
 *
 * Keep shipped exports, callback order and compiler-sensitive forms intact.
 * HANDOFF.md records the toolchain and the byte-identical rebuild contract.
 */

#include "gcomm.h"
#include "majorbbs.h"
#include "filexfer.h"

#include "CHRVMSG.H"               /* message numbers, from CHRVIEW2.MSG   */

#define FILSIZ   40                /* size of a file name in CHRVIEW.DAT   */
#define DSCSIZ   80                /* size of a file description           */
#define NAMSIZ   100               /* size of a user's current file name   */
#define SRCSIZ   30                /* size of a search string              */
#define LINSIZ   256               /* size of a line buffer                */
#define PTHSIZ   512               /* size of a path or expanded line      */
#define BACKUP   260L              /* bytes to step back to find last line */
#define CODSIZ   9                 /* size of an activation code           */

                                   /* substates (usrptr->substt)           */
#define SSENTRY  0                 /*   entering the module                */
#define SSMENU   1                 /*   at the file menu                   */
#define SSVIEW   2                 /*   viewing a file                     */
#define SSSRCH   3                 /*   typing a search string             */
#define SSIDLE   4                 /*   (never set) ignore input           */
#define SSHELP   5                 /*   reading the help screen            */
#define SSSYSOP  10                /*   at the sysop menu                  */
#define SSADD    11                /*   adding a file                      */
#define SSREMOVE 12                /*   removing a file                    */
#define SSOTHER  14                /*   viewing a file not on the list     */
#define SSEXIT   99                /*   leave the module                   */

                                   /* escape sequence states               */
#define ESNONE   0                 /*   not in a sequence                  */
#define ESGOT    1                 /*   got ESC                            */
#define ESBRKT   2                 /*   got ESC [                          */

                                   /* keys, for viewkey()                  */
#define KEYUP    0
#define KEYDOWN  1
#define KEYPGUP  2
#define KEYPGDN  3
#define KEYHOME  4
#define KEYEND   5

                                   /* moves, for moveview()                */
#define MVUP     1
#define MVDOWN   2
#define MVPGUP   3
#define MVPGDN   4
#define MVHOME   5
#define MVEND    6

#define BARTOP   1                 /* option bar at top of screen (TOPBTTM)*/

struct viewer {                    /* what each user is viewing            */
     FILE *fp; /* +0x00 the open file, or NULL */
     char fname[NAMSIZ]; /* +0x04 its name */
     char dlpath[NAMSIZ]; /* +0x68 its directory, for a download */
     long curpos; /* +0xCC file position of top line */
     long fillen; /* +0xD0 length of the file */
     char nlines; /* +0xD4 lines of text on the screen, less 1 */
     int linlen; /* +0xD5 longest line to read */
     char srch[SRCSIZ]; /* +0xD7 text to search for */
     int escstt; /* +0xF5 escape sequence state */
     char scnbrk; /* +0xF7 user's own page length */
     int addstt; /* +0xF8 step in adding or removing a file */
     char direct; /* +0xFA came straight from a menu page? */
     char srching; /* +0xFB background search in progress? */
     char noinjo; /* +0xFC had NOINJO before viewing? */
};

struct filrec {                    /* CHRVIEW.DAT record                   */
     char name[FILSIZ]; /* +0x00 file name */
     char desc[DSCSIZ]; /* +0x28 description */
};

void EXPORT init__chrviewmod(void);
int  chrlon(void);
int  chrstt(void);
void chrhup(void);
void chrfin(void);
char keyhdl(int chan,int c);
void showhelp(void);
char helpkey(int chan,int c);
void download(void);
int  tagfile(int tshcod);
int  cntfiles(void);
void iniusers(void);
void resetusr(struct viewer *vptr,int first);
void alcfiles(void);
void frefiles(void);
void lodfiles(void);
void showmenu(void);
int  menuinp(void);
void sysopinp(void);
void sysopmenu(void);
void viewother(void);
void viewname(char *name);
void viewkey(int key);
int  viewnum(int num);
void lstdone(void);
void moveview(int move);
void clsview(void);
void savepos(void);
void nextline(void);
void prevline(void);
void pagedown(void);
void pageup(void);
void gohome(void);
void goend(void);
void drawbot(void);
void drawtop(void);
void drawscn(void);
void drawbar(void);
void srchtsk(int taskid);
void addfile(void);
int  filexist(char *name);
void savefile(void);
void rmvfile(void);
void delfile(char *name);
void gencode(void);
void gotorc(int col,int row);
char *dblpct(char *line);
char *tvfname(void);
char *tvfillen(void);
void clrscn(void);

struct module chrviewmod={         /* module interface block               */
     "",                           /*    description for main menu         */
     chrlon,                       /*    user logon supplemental routine   */
     chrstt,                       /*    input routine if selected         */
     dfsthn,                       /*    status-input routine if selected  */
     NULL,                         /*    "injoth" routine for this module  */
     NULL,                         /*    user logoff supplemental routine  */
     chrhup,                       /*    hangup (lost carrier) routine     */
     NULL,                         /*    midnight cleanup routine          */
     NULL,                         /*    delete-account routine            */
     chrfin                        /*    finish-up (sys shutdown) routine  */
};

char isreg=0;                      /* is this copy registered?             */

char regtab[]={                    /* digit positions and weights, gencode()*/
     0,6,3,2,
     7,0,5,4,3,4,
     0,6,6,2,0,
     7,1,0,6,1,
     6,6,7,3,
     4,0,1,7,
     1,4,
     0,0,4,
     3,3
};

struct viewer newview={            /* a user who is viewing nothing        */
     NULL,"","",0L,0L,23,80,"",ESNONE,0,0,0,0,0
};

struct viewer *viewers;            /* one per channel                      */
struct filrec *filbuf;             /* CHRVIEW.DAT record buffer            */
struct filrec *files;              /* the file list, in memory             */
int chrstat;                       /* this module's state number           */
FILE *chrmb;                       /* message file block                   */
BTVFILE *chrbb;                    /* CHRVIEW.DAT file block               */
int nfiles;                        /* number of files in the list          */
int topbttm;                       /* option bar position: BARTOP or not   */
int txtstart;                      /* lines the option bar needs           */
char regcode[CODSIZ];              /* activation code of this system       */
int bpercycl;                      /* bytes to search per cycle            */

/*
 * Initialize the terminal file viewer.
 * Open messages and the file catalog, allocate sessions and register callbacks.
 * Original address: 0002:0000.
 */
void EXPORT
init__chrviewmod(void)             /* module initialisation                */
{
     char actcode[10];

     stzcpy(chrviewmod.descrp,gmdnam("CHRVIEW2.mdf"),MNMSIZ);
     chrstat=register_module(&chrviewmod);
     chrmb=opnmsg("chrview2.mcv");
     chrbb=opnbtv("CHRVIEW.DAT",sizeof(struct filrec));
     filbuf=(struct filrec *)alczer(sizeof(struct filrec));
     register_textvar("FVFILNAM",tvfname);
     register_textvar("FVFILLEN",tvfillen);
     setmbk(chrmb);
     topbttm=tokopt(TOPBTTM,"TOP","BOTTOM",NULL);
     txtstart=numopt(TXTSTART,1,5);
     bpercycl=numopt(BPERCYCL,512,16384);
     iniusers();
     nfiles=cntfiles();
     alcfiles();
     lodfiles();
     initask(srchtsk);
     strcpy(actcode,stgopt(ACTCOD));
     gencode();
     if (sameas(regcode,actcode)) {
          isreg=1;
          shocst(spr("%s %s Registered","Cheersoft FileViewer","v2.0"),
                 spr("Support: %s [Voice] or %s [BBS]","(908)591-1234",
                     "(908)591-1171"));
     }
     else {
          isreg=0;
          shocst(spr("%s %s Unregistered!","Cheersoft FileViewer","v2.0"),
                 spr("Please call %s or %s to register!","(908)591-1234",
                     "(800)254-3525"));
     }
     rstmbk();
}

/*
 * Reset the viewer session when a user logs on.
 * Use the current channel and return control to the server.
 * Original address: 0002:01A1.
 */
int
chrlon(void)                       /* user logon                           */
{
     resetusr(&viewers[usrnum],0);
     return(0);
}

/*
 * Dispatch a line of terminal input.
 * Read the user substate and parsed input; return whether viewing continues.
 * Original address: 0002:01D1.
 */
int
chrstt(void)                       /* line of input from a user            */
{
     int rc;

     do {
          switch (usrptr->substt) {
          case SSENTRY:
               if (!isreg && !(usaptr->flags&HASMST)) {
                    prf("\r\rSorry, you do not have access to this module!\r");
                    prf("Please ask your sysop to register!\r");
                    outprf(usrnum);
                    return(0);
               }
               if (menupg->cmdstg[0] == '\0') {
                    bgncnc();
                    cncchr();
                    usrptr->substt=SSMENU;
                    if (morcnc() == '\0') {
                         cncall();
                         endcnc();
                         showmenu();
                         return(1);
                    }
                    break;
               }
               if (filexist(menupg->cmdstg)) {
                    viewers[usrnum].direct=1;
                    viewname(menupg->cmdstg);
                    return(1);
               }
               setmbk(chrmb);
               prfmsg(ERROPEN);
               rstmbk();
               outprf(usrnum);
               return(0);
          case SSMENU:
               rc=menuinp();
               switch (rc) {
               case 1:
                    showmenu();
               }
               return(rc);
          case SSVIEW:
               btuchi(usrnum,keyhdl);
               return(1);
          case SSHELP:
               usrptr->substt=SSVIEW;
               drawscn();
               drawbar();
               cncall();
               return(1);
          case SSSRCH:
               if (margc == 0) {
                    strcpy(viewers[usrnum].srch,"\0");
                    usrptr->substt=SSVIEW;
                    btuchi(usrnum,keyhdl);
                    setmbk(chrmb);
                    prfmsg(PRMCOORD);
                    rstmbk();
                    outprf(usrnum);
                    return(1);
               }
               viewers[usrnum].srching=1;
               rstrin();
               if (inplen > 1 && input[0] != '/') {
                    stzcpy(viewers[usrnum].srch,input,SRCSIZ);
               }
               return(1);
          case SSIDLE:
               return(1);
          case SSSYSOP:
               sysopinp();
               return(1);
          case SSADD:
               addfile();
               return(1);
          case SSREMOVE:
               rmvfile();
               return(1);
          case SSOTHER:
               viewother();
               return(1);
          case SSEXIT:
               return(0);
          default:
               btuchi(usrnum,NULL);
               return(1);
          }
     } while (!endcnc());
     return(0);
}

/*
 * Close the viewing file after a lost carrier.
 * Use the current channel session and leave the shipped cleanup order intact.
 * Original address: 0002:04D0.
 */
void
chrhup(void)                       /* a user hung up                       */
{
     if (viewers[usrnum].fp != NULL) {
          fclose(viewers[usrnum].fp);
     }
}

/*
 * Close the viewer resources at server shutdown.
 * Release the message block and the file-catalog database.
 * Original address: 0002:0516.
 */
void
chrfin(void)                       /* system shutdown                      */
{
     clsmsg(chrmb);
     clsbtv(chrbb);
}

/*
 * Interpret a viewing key and its escape-sequence state.
 * Temporarily select chan, dispatch c and restore the caller channel.
 * Original address: 0002:0542.
 */
char
keyhdl(                            /* a key was pressed while viewing      */
int chan,                          /*   channel                            */
int c)                             /*   the key                            */
{
     int savusn;

     savusn=usrnum;
     curusr(chan);
     switch (viewers[usrnum].escstt) {
     case ESNONE:
          switch (c) {
          case '8':
               viewkey(KEYUP);
               break;
          case '2':
               viewkey(KEYDOWN);
               break;
          case '7':
               viewkey(KEYHOME);
               break;
          case '1':
               viewkey(KEYEND);
               break;
          case '9':
               viewkey(KEYPGUP);
               break;
          case '3':
               viewkey(KEYPGDN);
               break;
          case '\x1b':
               viewers[usrnum].escstt=ESGOT;
               break;
          case '/':
               usrptr->substt=SSSRCH;
               prf("/");
               outprf(chan);
               btuchi(chan,NULL);
               break;
          case 'd':
          case 'D':
               clrscn();
               download();
               break;
          case 'x':
          case 'X':
               if (!viewers[usrnum].noinjo) {
                    usrptr->flags&=~NOINJO;
               }
               clsview();
               btuchi(chan,NULL);
               prf("\x1b[1;%dr\x1b[0m",usaptr->scnfse);
               outprf(usrnum);
               clrscn();
               btucpc(chan,viewers[usrnum].scnbrk);
               if (!viewers[usrnum].direct) {
                    usrptr->substt=SSMENU;
                    chiinp(chan,'\r');
               }
               else {
                    usrptr->substt=SSEXIT;
               }
               break;
          case '\f':
               prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart);
               outprf(usrnum);
               clrscn();
               drawscn();
               drawbar();
               prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart);
               outprf(usrnum);
               break;
          case '?':
               showhelp();
               break;
          }
          break;
     case ESGOT:
          if (c == '[') {
               viewers[usrnum].escstt=ESBRKT;
          }
          else {
               viewers[usrnum].escstt=ESNONE;
          }
          break;
     case ESBRKT:
          switch (c) {
          case 'K':
               viewkey(KEYEND);
               viewers[usrnum].escstt=ESNONE;
               break;
          case 'H':
               viewkey(KEYHOME);
               viewers[usrnum].escstt=ESNONE;
               break;
          case 'A':
               viewkey(KEYUP);
               viewers[usrnum].escstt=ESNONE;
               break;
          case 'B':
               viewkey(KEYDOWN);
               viewers[usrnum].escstt=ESNONE;
               break;
          default:
               viewers[usrnum].escstt=ESNONE;
               break;
          }
          break;
     }
     curusr(savusn);
     return(0);
}

/*
 * Display the viewer help screen.
 * Update the current session input handler and send the help messages.
 * Original address: 0002:085B.
 */
void
showhelp(void)                     /* show the help screen                 */
{
     usrptr->substt=SSHELP;
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart+1);
     outprf(usrnum);
     prf("\x1b[0m");
     outprf(usrnum);
     clrscn();
     setmbk(chrmb);
     prfmsg(HELPSCRN);
     outprf(usrnum);
     rstmbk();
     btuchi(usrnum,helpkey);
}

/*
 * Return from the help screen after a keypress.
 * Use chan to restore the view; the key value itself is unused.
 * Original address: 0002:0919.
 */
char
helpkey(                           /* a key was pressed at the help screen */
int chan,                          /*   channel                            */
int c)                             /*   (unused) the key                   */
{
     int savusn;

     savusn=usrnum;
     curusr(chan);
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart);
     outprf(usrnum);
     clrscn();
     drawscn();
     drawbar();
     btuchi(usrnum,keyhdl);
     curusr(savusn);
     return(0);
}

/*
 * Offer the current file for download.
 * Use the session file name and directory and invoke the server transfer API.
 * Original address: 0002:09AC.
 */
void
download(void)                     /* offer the current file for download  */
{
     char *name;
     char *base;
     char path[PTHSIZ];

     strcpy(path,viewers[usrnum].fname);
     base=name=path;
     name=base+(strlen(base)-1);
     while (name != base) {
          if (*name == '\\') {
               name++;
               break;
          }
          name--;
     }
     btuchi(usrnum,NULL);
     *margv[0]='\0';
     if (ftgnew() == 0) {
          ftgsbm("");
          btuchi(usrnum,keyhdl);
     }
     else {
          stzcpy(ftgptr->tagspc,name,TSLENG);
          *name='\0';
          strcpy(viewers[usrnum].dlpath,base);
          ftgptr->tshndl=tagfile;
          ftgsbm("?");
     }
     outprf(usrnum);
}

/*
 * Process the download tagging callback.
 * Interpret the transfer status and restore the terminal viewer when finished.
 * Original address: 0002:0B0A.
 */
int
tagfile(                           /* tagspec handler, for the download    */
int tshcod)                        /*   function code                      */
{
     int rc;

     switch (tshcod) {
     case TSHDSC:
          sprintf(tshmsg,"file %s",ftgptr->tagspc);
          rc=1;
          break;
     case TSHBEG:
          sprintf(tshmsg,"%s%s",viewers[usrnum].dlpath,ftgptr->tagspc);
          strcpy(ftfscb->fname,ftgptr->tagspc);
          rc=1;
          break;
     case TSHVIS:
          rc=1;
          break;
     case TSHFIN:
          usrptr->state=chrstat;
          usrptr->substt=SSVIEW;
          cncall();
          btuchi(usrnum,keyhdl);
          drawscn();
          drawbar();
          cncall();
          chiinp(usrnum,'\f');
          chiinp(usrnum,'\r');
     /* (sic) Preserve the preceding completion case falling through to the default. */
     default:
          rc=1;
          break;
     }
     return(rc);
}

/*
 * Count the entries in the file catalog.
 * Walk CHRVIEW.DAT and return the number of records found.
 * Original address: 0002:0C40.
 */
int
cntfiles(void)                     /* count the records of CHRVIEW.DAT     */
{
     int count;

     count=1;
     setbtv(chrbb);
     if (!alobtv(filbuf,0)) {
          return(0);
     }
     while (agtbtv(filbuf,filbuf->name,0)) {
          count++;
     }
     return(count);
}

/*
 * Initialize the per-channel viewer table.
 * Reset every session using the shared empty-session template.
 * Original address: 0002:0CB0.
 */
void
iniusers(void)                     /* allocate and clear the user array    */
{
     int i;

     viewers=(struct viewer *)alczer(nterms*sizeof(struct viewer));
     for (i=0 ; i < nterms ; i++) {
          resetusr(&viewers[i],1);
     }
}

/*
 * Reset one viewer session.
 * Apply the supplied channel defaults and release its previous session state.
 * Original address: 0002:0D10.
 */
void
resetusr(                          /* clear one user's viewer              */
struct viewer *vptr,               /*   the viewer to clear                */
int first)                         /*   1=at start-up, no user is on       */
{
     struct viewer view=newview;

     if (!first) {
          view.nlines=usaptr->scnfse-txtstart-1;
          view.scnbrk=usaptr->scnbrk;
     }
     *vptr=view;
}

/*
 * Allocate the in-memory file catalog.
 * Size the allocation from nfiles, retaining the original empty-catalog case.
 * Original address: 0002:0D77.
 */
void
alcfiles(void)                     /* allocate the file list               */
{
     files=nfiles ? (struct filrec *)alczer(nfiles*sizeof(struct filrec)) : NULL;
}

/*
 * Release the in-memory file catalog.
 * Free the module-owned files array before it is reloaded.
 * Original address: 0002:0DA4.
 */
void
frefiles(void)                     /* free the file list                   */
{
     if (files != NULL) {
          free(files);
     }
}

/*
 * Load the file catalog into memory.
 * Read each CHRVIEW.DAT record into the allocated files array.
 * Original address: 0002:0DC9.
 */
void
lodfiles(void)                     /* read CHRVIEW.DAT into the file list  */
{
     int i;

     setbtv(chrbb);
     alobtv(filbuf,0);
     for (i=0 ; i < nfiles ; i++) {
          strcpy(files[i].name,filbuf->name);
          strcpy(files[i].desc,filbuf->desc);
          setbtv(chrbb);
          agtbtv(filbuf,filbuf->name,0);
     }
}

/*
 * Display the available files.
 * Use the current message block and send the file menu and prompt.
 * Original address: 0002:0E90.
 */
void
showmenu(void)                     /* show the file menu                   */
{
     int i;

     setmbk(chrmb);
     prfmsg(MNUHEAD);
     if (nfiles == 0) {
          prfmsg(NOFILES);
     }
     else {
          for (i=1 ; i <= nfiles ; i++) {
               prfmsg(MNUNTRY,i,files[i-1].name,files[i-1].desc);
          }
     }
     if (hasmkey(USEKEY)) {
          prfmsg(SYSOPTN);
     }
     prfmsg(MNUTAIL);
     prfmsg(PROMPT);
     outprf(usrnum);
     rstmbk();
}

/*
 * Interpret input at the file menu.
 * Select a file or another menu and return the resulting module-control state.
 * Original address: 0002:0F42.
 */
int
menuinp(void)                      /* input at the file menu               */
{                                  /*   0=exit 1=show menu again 2=done    */
     if (margc == 0) {
          return(1);
     }
     if (sameas(margv[0],"s") && hasmkey(USEKEY)) {
          usrptr->substt=SSSYSOP;
          sysopmenu();
          return(2);
     }
     if (sameas(margv[0],"x")) {
          return(0);
     }
     if (atoi(margv[0]) <= 0 || atoi(margv[0]) > nfiles) {
          setmbk(chrmb);
          prfmsg(INVSLCT);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     return(viewnum(atoi(margv[0])));
}

/*
 * Interpret input at the catalog administration menu.
 * Set the add, remove or arbitrary-file substate for the current user.
 * Original address: 0002:1050.
 */
void
sysopinp(void)                     /* input at the sysop menu              */
{
     if (margc == 0) {
          sysopmenu();
     }
     else if (sameas(margv[0],"x")) {
          usrptr->substt=SSMENU;
          showmenu();
     }
     else if (atoi(margv[0]) > 0 && atoi(margv[0]) <= 3) {
          switch (atoi(margv[0])) {
          case 1:
               usrptr->substt=SSADD;
               viewers[usrnum].addstt=1;
               margc=0;
               addfile();
               break;
          case 2:
               usrptr->substt=SSREMOVE;
               viewers[usrnum].addstt=3;
               margc=0;
               rmvfile();
               break;
          case 3:
               usrptr->substt=SSOTHER;
               margc=0;
               viewother();
               break;
          }
     }
}

/*
 * Display the catalog administration menu.
 * Send the sysop prompt using the viewer message block.
 * Original address: 0002:11A8.
 */
void
sysopmenu(void)                    /* show the sysop menu                  */
{
     setmbk(chrmb);
     prfmsg(SYSOMENU);
     outprf(usrnum);
     rstmbk();
}

/*
 * Open an arbitrary file requested by the sysop.
 * Use parsed input and select either ANSI viewing or a plain listing.
 * Original address: 0002:11E1.
 */
void
viewother(void)                    /* view a file that is not on the list  */
{
     if (margc == 0) {
          setmbk(chrmb);
          prfmsg(NTERDL);
          outprf(usrnum);
          rstmbk();
     }
     else if (!sameas(margv[0],"x") && filexist(margv[0])) {
          if (viewers[usrnum].fp != NULL) {
               clsview();
          }
          viewers[usrnum].fp=fopen(margv[0],"rt");
          if (viewers[usrnum].fp == NULL) {
               setmbk(chrmb);
               prf("Unable to open file!\r");
               outprf(usrnum);
               rstmbk();
          }
          else {
               if (!(usrptr->flags&NOINJO)) {
                    viewers[usrnum].noinjo=0;
               }
               else {
                    viewers[usrnum].noinjo=1;
               }
               usrptr->flags|=NOINJO;
               setmbk(chrmb);
               prfmsg(FILOPEND);
               outprf(usrnum);
               /* (sic) The vendor records parsed input even when the open used a supplied name. */
               stzcpy(viewers[usrnum].fname,margv[0],NAMSIZ);
               if (!(usaptr->ansifl&ANSON)) {
                    clrprf();
                    listing(margv[0],lstdone);
                    clsview();
                    clrprf();
                    rstmbk();
               }
               else {
                    viewers[usrnum].curpos=viewers[usrnum].fillen
                         =filelength(fileno(viewers[usrnum].fp));
                    gohome();
                    drawscn();
                    drawbar();
                    usrptr->substt=SSVIEW;
                    btuchi(usrnum,keyhdl);
               }
          }
     }
     else {
          usrptr->substt=SSSYSOP;
          margc=0;
          sysopinp();
     }
}

/*
 * Open a file selected by name.
 * Use name for the open; preserve the shipped bookkeeping and listing behavior.
 * Original address: 0002:1490.
 */
void
viewname(                          /* view a file, given its name          */
char *name)                        /*   file name                          */
{
     if (viewers[usrnum].fp != NULL) {
          clsview();
     }
     viewers[usrnum].fp=fopen(name,"rt");
     if (viewers[usrnum].fp == NULL) {
          setmbk(chrmb);
          prfmsg(ERROPEN);
          outprf(usrnum);
     }
     else {
          if (!(usrptr->flags&NOINJO)) {
               viewers[usrnum].noinjo=0;
          }
          else {
               viewers[usrnum].noinjo=1;
          }
          usrptr->flags|=NOINJO;
          setmbk(chrmb);
          prfmsg(FILOPEND);
          outprf(usrnum);
          /* (sic) The vendor records parsed input even when the open used a supplied name. */
          stzcpy(viewers[usrnum].fname,margv[0],NAMSIZ);
          if (!(usaptr->ansifl&ANSON)) {
               clrprf();
               listing(margv[0],lstdone);
               clsview();
               clrprf();
          }
          else {
               viewers[usrnum].curpos=viewers[usrnum].fillen
                    =filelength(fileno(viewers[usrnum].fp));
               gohome();
               drawscn();
               drawbar();
               usrptr->substt=SSVIEW;
               btuchi(usrnum,keyhdl);
          }
     }
     rstmbk();
}

/*
 * Translate a cursor key into a viewing movement.
 * Dispatch key to the movement handler and retain its prompt behavior.
 * Original address: 0002:16AC.
 */
void
viewkey(                           /* act on a cursor key                  */
int key)                           /*   KEYUP, KEYDOWN, ...                */
{
     switch (key) {
     case KEYUP:
          moveview(MVUP);
          break;
     case KEYDOWN:
          moveview(MVDOWN);
          break;
     case KEYHOME:
          moveview(MVHOME);
          break;
     case KEYEND:
          setmbk(chrmb);
          prfmsg(STARTLIN);
          rstmbk();
          moveview(MVEND);
          break;
     case KEYPGUP:
          moveview(MVPGUP);
          break;
     case KEYPGDN:
          moveview(MVPGDN);
          break;
     }
}

/*
 * Open a numbered catalog entry.
 * Use one-based num; return 1 on failure or plain listing, 2 for ANSI viewing.
 * Original address: 0002:1712.
 */
int
viewnum(                           /* view a file, given its menu number   */
int num)                           /*   number, from 1                     */
{                                  /*   returns 1=could not, 2=viewing     */
     if (viewers[usrnum].fp != NULL) {
          clsview();
     }
     viewers[usrnum].fp=fopen(files[num-1].name,"rt");
     if (viewers[usrnum].fp == NULL) {
          setmbk(chrmb);
          prfmsg(ERROPEN);
          outprf(usrnum);
          rstmbk();
          return(1);
     }
     if (!(usrptr->flags&NOINJO)) {
          viewers[usrnum].noinjo=0;
     }
     else {
          viewers[usrnum].noinjo=1;
     }
     usrptr->flags|=NOINJO;
     setmbk(chrmb);
     prfmsg(FILOPEND);
     outprf(usrnum);
     stzcpy(viewers[usrnum].fname,files[num-1].name,NAMSIZ);
     if (!(usaptr->ansifl&ANSON)) {
          clrprf();
          listing(files[num-1].name,lstdone);
          clsview();
          clrprf();
          showmenu();
          rstmbk();
          return(1);
     }
     btucpc(usrnum,0);
     viewers[usrnum].curpos=viewers[usrnum].fillen
          =filelength(fileno(viewers[usrnum].fp));
     usrptr->substt=SSVIEW;
     btuchi(usrnum,keyhdl);
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart);
     outprf(usrnum);
     clrscn();
     gohome();
     drawscn();
     drawbar();
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart+1);
     outprf(usrnum);
     rstmbk();
     return(2);
}

/*
 * Return from a plain terminal listing.
 * Restore the viewer module state and file-menu substate.
 * Original address: 0002:19DF.
 */
void
lstdone(void)                      /* a non-ANSI listing is done           */
{
     usrptr->state=chrstat;
     usrptr->substt=SSMENU;
}

/*
 * Move the viewing window through the open file.
 * Interpret move, adjust the top-line position and redraw the affected text.
 * Original address: 0002:1A0C.
 */
void
moveview(                          /* move through the file                */
int move)                          /*   MVUP, MVDOWN, ...                  */
{
     char line[LINSIZ];

     switch (move) {
     case MVUP:
          if (viewers[usrnum].curpos != 0L) {
               prevline();
               drawtop();
          }
          break;
     case MVDOWN:
          fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
          if (!feof(viewers[usrnum].fp)) {
               fseek(viewers[usrnum].fp,viewers[usrnum].curpos,SEEK_SET);
               nextline();
               drawbot();
          }
          break;
     case MVPGUP:
          if (viewers[usrnum].curpos != 0L) {
               pageup();
               drawscn();
          }
          break;
     case MVPGDN:
          if (viewers[usrnum].curpos < viewers[usrnum].fillen) {
               pagedown();
               drawscn();
          }
          break;
     case MVHOME:
          gohome();
          drawscn();
          break;
     case MVEND:
          goend();
          drawscn();
          break;
     }
     return;
}

/*
 * Close the file in the current viewer session.
 * Clear its stored name and search text in the original order.
 * Original address: 0002:1B71.
 */
void
clsview(void)                      /* close the current file               */
{
     fclose(viewers[usrnum].fp);
     strcpy(viewers[usrnum].fname,"\0");
     strcpy(viewers[usrnum].srch,"\0");
}

/*
 * Remember the current file position as the top line.
 * Update the current session from ftell on its open stream.
 * Original address: 0002:1BEE.
 */
void
savepos(void)                      /* make this file position the top line */
{
     viewers[usrnum].curpos=ftell(viewers[usrnum].fp);
}

/*
 * Advance the viewing window by one line.
 * Read with the session line limit and save the resulting top-line position.
 * Original address: 0002:1C3A.
 */
void
nextline(void)                     /* move the top line down by one        */
{
     char line[LINSIZ];

     fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
     savepos();
}

/*
 * Move the viewing window back by one line.
 * Scan from the bounded backup position and save the preceding line offset.
 * Original address: 0002:1C88.
 */
void
prevline(void)                     /* move the top line up by one          */
{
     long pos;
     char line[LINSIZ];

     if (viewers[usrnum].curpos <= BACKUP) {
          fseek(viewers[usrnum].fp,0L,SEEK_SET);
     }
     else {
          fseek(viewers[usrnum].fp,-BACKUP,SEEK_CUR);
     }
     do {
          pos=ftell(viewers[usrnum].fp);
          fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
     } while (ftell(viewers[usrnum].fp) < viewers[usrnum].curpos);
     fseek(viewers[usrnum].fp,pos,SEEK_SET);
     savepos();
}

/*
 * Advance the viewing window by one screen.
 * Repeat nextline for the current session page height.
 * Original address: 0002:1DB3.
 */
void
pagedown(void)                     /* move the top line down by a screen   */
{
     int i;

     for (i=1 ; i <= viewers[usrnum].nlines ; i++) {
          nextline();
     }
}

/*
 * Move the viewing window back by one screen.
 * Repeat prevline for the current session page height.
 * Original address: 0002:1DF1.
 */
void
pageup(void)                       /* move the top line up by a screen     */
{
     int i;

     for (i=0 ; i < viewers[usrnum].nlines ; i++) {
          prevline();
     }
}

/*
 * Move the viewing window to the start of the file.
 * Seek to byte zero and save the new top-line position.
 * Original address: 0002:1E2F.
 */
void
gohome(void)                       /* move to the start of the file        */
{
     fseek(viewers[usrnum].fp,0L,SEEK_SET);
     savepos();
}

/*
 * Move the viewing window to the last line.
 * Seek to end, save the position and step back to the preceding line.
 * Original address: 0002:1E67.
 */
void
goend(void)                        /* move to the last line of the file    */
{
     fseek(viewers[usrnum].fp,0L,SEEK_END);
     savepos();
     prevline();
}

/*
 * Scroll upward and draw the new bottom line.
 * Send ANSI text and restore the file stream to the saved top-line position.
 * Original address: 0002:1EA3.
 */
void
drawbot(void)                      /* scroll up, draw the bottom line      */
{
     int i;
     char line[LINSIZ];

     for (i=1 ; i <= viewers[usrnum].nlines+1 ; i++) {
          fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
          if (feof(viewers[usrnum].fp)) {
               strcpy(line,"\r");
               break;
          }
     }
     if (topbttm == BARTOP) {
          prf("\x1b[%d;%dr",txtstart+1,viewers[usrnum].nlines+txtstart+1);
          gotorc(0,viewers[usrnum].nlines+txtstart);
     }
     else {
          prf("\x1b[1;%dr",viewers[usrnum].nlines+1);
          gotorc(0,viewers[usrnum].nlines);
     }
     prf("\r");
     setmbk(chrmb);
     if (strlen(viewers[usrnum].srch) != 0
      && samein(viewers[usrnum].srch,line)) {
          prfmsg(SRCHFND);
     }
     else {
          prfmsg(STARTLIN);
     }
     if (feof(viewers[usrnum].fp)) {
          if (viewers[usrnum].nlines == i) {
               setmbk(chrmb);
               strcpy(line,stgopt(EOFMSG));
          }
          else {
               strcpy(line,"");
          }
     }
     else {
          strcpy(line,dblpct(line));
          line[strlen(line)-1]='\0';
     }
     prf(line);
     prf("\x1b[K");
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart+1);
     prfmsg(PRMCOORD);
     outprf(usrnum);
     fseek(viewers[usrnum].fp,viewers[usrnum].curpos,SEEK_SET);
     rstmbk();
}

/*
 * Scroll downward and draw the new top line.
 * Send ANSI text and preserve the saved top-line file position.
 * Original address: 0002:218F.
 */
void
drawtop(void)                      /* scroll down, draw the top line       */
{
     char line[LINSIZ];

     fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
     fseek(viewers[usrnum].fp,viewers[usrnum].curpos,SEEK_SET);
     if (topbttm == BARTOP) {
          prf("\x1b[%d;%dr",txtstart+1,viewers[usrnum].nlines+txtstart+1);
          prf("\x1b[%d;1f",txtstart+1);
          prf("\x1bM");
          prf("\x1b[%d;1f",txtstart+1);
     }
     else {
          prf("\x1b[1;%dr",viewers[usrnum].nlines+1);
          prf("\x1b[1;1f");
          prf("\x1bM");
          prf("\x1b[1;1f");
     }
     setmbk(chrmb);
     if (strlen(viewers[usrnum].srch) != 0
      && samein(viewers[usrnum].srch,line)) {
          prfmsg(SRCHFND);
     }
     else {
          prfmsg(STARTLIN);
     }
     strcpy(line,dblpct(line));
     line[strlen(line)-1]='\0';
     prf(line);
     prf("\x1b[K");
     prf("\r");
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart+1);
     prfmsg(PRMCOORD);
     outprf(usrnum);
     rstmbk();
}

/*
 * Redraw the full viewer text area.
 * Apply search highlighting, send the prompt and restore the stream position.
 * Original address: 0002:23DB.
 */
void
drawscn(void)                      /* draw a whole screen of text          */
{
     int i;
     char line[LINSIZ];

     i=1;
     btuclo(usrnum);
     if (topbttm == BARTOP) {
          prf("\x1b[0m\x1b[%d;%dr",txtstart+1,
              viewers[usrnum].nlines+txtstart+1);
     }
     else {
          prf("\x1b[1;%dr",viewers[usrnum].nlines+1);
     }
     outprf(usrnum);
     clrscn();
     if (topbttm == BARTOP) {
          gotorc(0,txtstart);
     }
     else {
          gotorc(0,0);
     }
     setmbk(chrmb);
     while (!feof(viewers[usrnum].fp) && i <= viewers[usrnum].nlines+1) {
          fgets(line,viewers[usrnum].linlen+1,viewers[usrnum].fp);
          if (strlen(viewers[usrnum].srch) != 0
           && samein(viewers[usrnum].srch,line)) {
               prfmsg(SRCHFND);
          }
          else {
               prfmsg(STARTLIN);
          }
          if (feof(viewers[usrnum].fp)) {
               strcpy(line,stgopt(EOFMSG));
          }
          else {
               strcpy(line,dblpct(line));
               line[strlen(line)-1]='\0';
          }
          prf(line);
          prf("\x1b[K");
          if (i < viewers[usrnum].nlines+1) {
               prf("\r");
          }
          i++;
     }
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart+1);
     gotorc(0,0);
     prfmsg(PRMCOORD);
     outprf(usrnum);
     fseek(viewers[usrnum].fp,viewers[usrnum].curpos,SEEK_SET);
     rstmbk();
}

/*
 * Draw the viewer option bar.
 * Use the configured bar placement and restore the text scrolling region.
 * Original address: 0002:269A.
 */
void
drawbar(void)                      /* draw the option bar                  */
{
     if (topbttm == BARTOP) {
          prf("\x1b[1;%dr",txtstart);
          gotorc(0,0);
     }
     else {
          prf("\x1b[%d;%dr",viewers[usrnum].nlines+1,
              viewers[usrnum].nlines+txtstart+1);
          gotorc(0,viewers[usrnum].nlines+1);
     }
     setmbk(chrmb);
     prfmsg(OPTIONS);
     prfmsg(PRMCOORD);
     prf("\x1b[1;%dr",viewers[usrnum].nlines+txtstart);
     outprf(usrnum);
     rstmbk();
}

/*
 * Search active viewer sessions during a background cycle.
 * Honor the per-cycle byte budget; restore the view when a search completes.
 * Original address: 0002:2780.
 */
void
srchtsk(                           /* background task: search files        */
int taskid)                        /*   (unused) task number               */
{
     char found;
     int chan;
     int savusn;
     long start;
     char line[LINSIZ];

     for (chan=0 ; chan < nterms ; chan++) {
          if (viewers[chan].srching) {
               start=ftell(viewers[chan].fp);
               found=0;
               fgets(line,viewers[chan].linlen+1,viewers[chan].fp);
               while (!feof(viewers[chan].fp) && !found
                && ftell(viewers[chan].fp)-start < bpercycl) {
                    fgets(line,viewers[chan].linlen+1,viewers[chan].fp);
                    if (samein(viewers[chan].srch,line)) {
                         found=1;
                    }
               }
               if (feof(viewers[chan].fp) || found) {
                    if (!found) {
                         fseek(viewers[chan].fp,viewers[chan].curpos,SEEK_SET);
                         prf("\x1b[1;%dr",viewers[chan].nlines+txtstart);
                         setmbk(chrmb);
                         savusn=usrnum;
                         curusr(chan);
                         drawscn();
                         drawbar();
                         prfmsg(SRCHNFND);
                         prfmsg(PRMCOORD);
                         outprf(usrnum);
                         curusr(savusn);
                         rstmbk();
                    }
                    else {
                         savusn=usrnum;
                         curusr(chan);
                         savepos();
                         prevline();
                         drawscn();
                         drawbar();
                         curusr(savusn);
                    }
                    usrptr->substt=SSVIEW;
                    cncall();
                    btuchi(chan,keyhdl);
                    viewers[chan].srching=0;
               }
          }
     }
}

/*
 * Handle the filename and description steps for a new catalog entry.
 * Read current parsed input and update the shared record buffer.
 * Original address: 0002:2A0A.
 */
void
addfile(void)                      /* sysop: add a file to the list        */
{
     switch (viewers[usrnum].addstt) {
     case 1:                       /*   file name                          */
          if (margc == 0) {
               setmbk(chrmb);
               prfmsg(ADDPRMP1);
               outprf(usrnum);
               rstmbk();
          }
          else if (sameas(margv[0],"x")) {
               usrptr->substt=SSSYSOP;
               sysopmenu();
          }
          else if (filexist(margv[0])) {
               stzcpy(filbuf->name,margv[0],FILSIZ);
               viewers[usrnum].addstt=2;
               setmbk(chrmb);
               prfmsg(ADDPRMP2);
               outprf(usrnum);
               rstmbk();
          }
          else {
               setmbk(chrmb);
               prfmsg(ADDPRMP1);
               outprf(usrnum);
               rstmbk();
          }
          break;
     case 2:                       /*   description                        */
          if (margc == 0) {
               setmbk(chrmb);
               /* (sic) The vendor prepares this prompt without sending it. */
               prfmsg(ADDPRMP2);
               rstmbk();
          }
          else if (sameas(margv[0],"x")) {
               usrptr->substt=SSSYSOP;
               sysopmenu();
          }
          else {
               rstrin();
               stzcpy(filbuf->desc,input,DSCSIZ);
               savefile();
               usrptr->substt=SSSYSOP;
               sysopmenu();
          }
          break;
     }
}

/*
 * Check whether the supplied file can be found.
 * Return success without retaining an open stream or directory search.
 * Original address: 0002:2B88.
 */
int
filexist(                          /* does this file exist?                */
char *name)                        /*   file name                          */
{
     FILE *fp;

     fp=fopen(name,"rt");
     if (fp != NULL) {
          fclose(fp);
          return(1);
     }
     return(0);
}

/*
 * Insert or update the prepared catalog record.
 * Write CHRVIEW.DAT, acknowledge the change and reload the memory catalog.
 * Original address: 0002:2BCE.
 */
void
savefile(void)                     /* write the new file to CHRVIEW.DAT    */
{
     setbtv(chrbb);
     if (acqbtv(NULL,filbuf->name,0)) {
          updbtv(filbuf);
     }
     else {
          insbtv(filbuf);
     }
     setmbk(chrmb);
     prfmsg(ADDED,filbuf->name,filbuf->desc);
     outprf(usrnum);
     frefiles();
     nfiles=cntfiles();
     alcfiles();
     lodfiles();
     rstmbk();
}

/*
 * Select a catalog entry for removal.
 * Read the current menu input, remove a valid choice and restore the sysop menu.
 * Original address: 0002:2C7C.
 */
void
rmvfile(void)                      /* sysop: remove a file from the list   */
{
     int i;

     setmbk(chrmb);
     if (margc == 0) {
          for (i=1 ; i <= nfiles ; i++) {
               prfmsg(MNUNTRY,i,files[i-1].name,files[i-1].desc);
          }
          prfmsg(RMVPRMPT);
          outprf(usrnum);
     }
     else if (sameas(margv[0],"x")) {
          usrptr->substt=SSSYSOP;
          sysopmenu();
     }
     else if (atoi(margv[0]) > 0 && atoi(margv[0]) <= nfiles) {
          delfile(files[atoi(margv[0])-1].name);
          usrptr->substt=SSSYSOP;
          sysopmenu();
     }
     else {
          prfmsg(RMVPRMPT);
          outprf(usrnum);
     }
     rstmbk();
}

/*
 * Remove a named entry from the catalog.
 * Delete the matching database record and reload the memory catalog.
 * Original address: 0002:2DA2.
 */
void
delfile(                           /* delete a file from CHRVIEW.DAT       */
char *name)                        /*   file name                          */
{
     setbtv(chrbb);
     if (acqbtv(NULL,name,0)) {
          delbtv();
          setmbk(chrmb);
          prfmsg(REMOVED,name);
          outprf(usrnum);
          rstmbk();
     }
     frefiles();
     nfiles=cntfiles();
     alcfiles();
     lodfiles();
}

/*
 * Retain the shipped internal support routine.
 * Keep its inputs, state updates and call order unchanged.
 * Original address: 0002:2E2B.
 */
void
gencode(void)                      /* work out regcode from the system's   */
{                                  /*   registration number                */
     regcode[0]=(bturno[regtab[0]]*bturno[regtab[1]]*regtab[2]
                +bturno[regtab[3]])%26+'A';
     regcode[1]=(bturno[regtab[4]]*regtab[5]
                +bturno[regtab[6]]*regtab[7]
                +bturno[regtab[8]]*regtab[9])%26+'A';
     regcode[2]=(bturno[regtab[10]]*regtab[11]
                +bturno[regtab[12]]*bturno[regtab[13]]+regtab[14])%26+'A';
     regcode[3]=(bturno[regtab[15]]+bturno[regtab[16]]+bturno[regtab[17]]
                +bturno[regtab[18]]*regtab[19])%26+'A';
     regcode[4]=(bturno[regtab[20]]+bturno[regtab[21]]*regtab[22]
                +bturno[regtab[23]])%26+'A';
     regcode[5]=(bturno[regtab[24]]*regtab[25]
                +bturno[regtab[26]]+regtab[27])%26+'A';
     regcode[6]=(bturno[regtab[28]]*bturno[regtab[29]])%26+'A';
     regcode[7]=(bturno[regtab[30]]
                +bturno[regtab[31]]*bturno[regtab[32]])%26+'A';
     regcode[8]='\0';
}

/*
 * Position the terminal cursor.
 * Convert zero-based col and row into the ANSI cursor-position sequence.
 * Original address: 0002:30EE.
 */
void
gotorc(                            /* move the cursor                      */
int col,                           /*   column, from 0                     */
int row)                           /*   row, from 0                        */
{
     prf("\x1b[%d;%df",row+1,col+1);
}

/*
 * Escape percent signs before passing a line to prf.
 * Read line and preserve the shipped local-buffer return behavior.
 * Original address: 0002:3114.
 */
char *
dblpct(                            /* double a leading % sign, for prf()   */
char *line)                        /*   text                               */
{                                  /*   returns text in a local buffer (!) */
     char *cp;
     char expbuf[PTHSIZ];

     cp=expbuf;
     do {
          if (*line == '%') {
               *cp='%';
               cp++;
          }
          *cp=*line;
          line++;
          cp++;
     } while (*line != '\0');
     *cp='\0';
     /* (sic) The vendor returns a local buffer; keep the original lifetime bug. */
     return(expbuf);
}

/*
 * Return the current viewing filename text variable.
 * Use the current session; return the original empty literal when no file is open.
 * Original address: 0002:3163.
 */
char *
tvfname(void)                      /* text variable FVFILNAM: file name    */
{
     if (viewers[usrnum].fp != NULL) {
          return(viewers[usrnum].fname);
     }
     return("\0");
}

/*
 * Return the current file-length text variable.
 * Format the session file length or return the original empty literal.
 * Original address: 0002:31A4.
 */
char *
tvfillen(void)                     /* text variable FVFILLEN: file length  */
{
     if (viewers[usrnum].fp != NULL) {
          return(l2as(viewers[usrnum].fillen));
     }
     return("\0");
}

/*
 * Clear the terminal viewing area.
 * Send the ANSI clear and preserve the original output-control calls.
 * Original address: 0002:31F4.
 */
void
clrscn(void)                       /* clear the screen                     */
{
     prf("\x1b[2J");
     btuxnf(usrnum,0,0);
     outprf(usrnum);
     btuxnf(usrnum,0,19);
}
