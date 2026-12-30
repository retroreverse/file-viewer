/*
 * DANTXT.C - Labyrinth Text File Viewer 1.00 for Worldgroup NT.
 *
 * Keep shipped exports, callback order and compiler-sensitive forms intact.
 * HANDOFF.md records the toolchain and the byte-identical rebuild contract.
 */

#include "gcomm.h"
#include "majorbbs.h"
#include "gcsp.h"
#include "gcspsrv.h"

#include "DANTXTM.H"               /* message numbers, from DANTXT.MSG     */

#define BUFSIZ_  0x4000            /* size of the reply buffer, 16K        */
#define REGDIGS  8                 /* digits in a system registration no.  */
#define ACTBASE  9876544L          /* activation code: weight of 1st digit */

VOID EXPORT init__dantxt(VOID);

static VOID danread(INT direction,struct saunam *dpknam);
static VOID danwrite(struct saunam *dpknam,USHORT length,VOID *value);
static VOID danxfer(VOID);
static VOID danabort(VOID);
static INT  filexist(CHAR *path);
static INT  getpath(CHAR *name);
static INT  chkactv(VOID);

INT isreg=0;                       /* is this copy registered?             */

struct agent danagt={              /* client/server agent                  */
     "DANTXT",                     /*   application ID                     */
     danread,                      /*   read request handler               */
     danwrite,                     /*   write request handler              */
     danxfer,                      /*   file transfer done                 */
     danabort                      /*   request aborted                    */
};

struct module danmod={""};         /* module block: only a name, no menu   */

CHAR *rootdir;                     /* root directory, from ROOTDIR option  */
CHAR *actcode;                     /* activation code, from ACTCODE option */
INT danstt;                        /* module state number                  */
CHAR *repbuf;                      /* reply buffer: path for the client    */
HMCVFILE danmb;                    /* message file block                   */

/*
 * Initialize the client text-file viewer.
 * Read the root-directory option, open messages and register the DANTXT agent.
 * Original address: 0x00401120.
 */
VOID EXPORT
init__dantxt(VOID)                 /* module initialisation                */
{
     register_agent(&danagt);
     stzcpy(danmod.descrp,gmdnam("DANTXT.MDF"),MNMSIZ);
     danstt=register_module(&danmod);
     dclmrq(sizeof(LONG));
     repbuf=(CHAR *)alcmem(BUFSIZ_);
     danmb=opnmsg("DANTXT.MCV");
     rootdir=pthopt(ROOTDIR);
     mkdir(rootdir);
     actcode=stgopt(ACTCODE);
     isreg=chkactv();
}

/*
 * Answer a client read request.
 * Interpret the requested packet and return a matching file or reject the request.
 * Original address: 0x004011AF.
 */
static VOID
danread(                           /* read request from the client         */
INT direction,                     /*   (unused) direction of the read     */
struct saunam *dpknam)             /*   dynapak name asked for             */
{
     CHAR *dpk;

     if (stdchk("")) {
          dpk=cnvs2d(dpknam);
          if (samepato("sa:isreg",dpk)) {
               rsp2read(dpknam,STGLEN,isreg ? "YES" : "NO",NULL);
               return;
          }
          if (samepato("saf:getdnld",dpk)) {
               if (getpath(itemidxd(dpk,1," "))) {
                    rsp2read(dpknam,STGLEN,repbuf,NULL);
               }
               else {
                    rejectreq();
               }
               return;
          }
          if (samepato("saf:get",dpk)) {
               if (getpath(itemidxd(dpk,1," "))) {
                    rsp2read(dpknam,STGLEN,repbuf,NULL);
               }
               else {
                    rejectreq();
               }
               return;
          }
          rejectreq();
          return;
     }
     rejectreq();
}

/*
 * Refuse a client write request.
 * Keep the shipped access-check call before rejecting the supplied request.
 * Original address: 0x004012BF.
 */
static VOID
danwrite(                          /* write request: always refused        */
struct saunam *dpknam,             /*   (unused) dynapak name              */
USHORT length,                     /*   (unused) length of the value       */
VOID *value)                       /*   (unused) value                     */
/* (sic) Retain the vendor callback and its empty conditional body. */
{
     /* (sic) The shipped callback leaves this conditional body empty. */
     if (stdchk("")) {
     }
     rejectreq();
}

/*
 * Handle a completed client transfer.
 * Preserve the shipped no-op completion callback and its request-state query.
 * Original address: 0x004012D7.
 */
static VOID
danxfer(VOID)                      /* a file transfer is done              */
/* (sic) Retain the vendor callback and its empty conditional body. */
{
     /* (sic) The shipped callback leaves this conditional body empty. */
     if (iswrite()) {
     }
}

/*
 * Handle an aborted client request.
 * Preserve the shipped no-op abort callback and its request-state query.
 * Original address: 0x004012E0.
 */
static VOID
danabort(VOID)                     /* a request was aborted                */
/* (sic) Retain the vendor callback and its empty conditional body. */
{
     /* (sic) The shipped callback leaves this conditional body empty. */
     if (iswrite()) {
     }
}

/*
 * Check whether the supplied file can be found.
 * Return success without retaining an open stream or directory search.
 * Original address: 0x004012E9.
 */
static INT
filexist(                          /* does this file exist?                */
CHAR *path)                        /*   path to look for                   */
{
     struct ffblk fb;

     return(fnd1st(&fb,path,0));
}

/*
 * Resolve a client filename below the configured root.
 * Use name to form the path; fill repbuf and return true when the file exists.
 * Original address: 0x0040130D.
 */
static INT
getpath(                           /* put path of a file in reply buffer   */
CHAR *name)                        /*   name, relative to root directory   */
{                                  /*   returns TRUE if the file exists    */
     if (filexist(spr("%s\\%s",rootdir,name))) {
          strcpy(repbuf,spr("%s\\%s",rootdir,name));
          return(TRUE);
     }
     return(FALSE);
}

/*
 * Retain the shipped internal support routine.
 * Keep its inputs, state updates and call order unchanged.
 * Original address: 0x00401363.
 */
static INT
chkactv(VOID)                      /* check the activation code            */
{                                  /*   returns TRUE if it is right        */
     INT i;
     LONG sum;
     CHAR digit[2];

     digit[1]='\0';
     sum=0L;
     for (i=0 ; i < REGDIGS ; i++) {
          digit[0]=bturno[i];
          sum+=atol(digit)*(i+ACTBASE);
     }
     return(sameas(l2as(sum),actcode) ? TRUE : FALSE);
}
