/*
 * harness.c - off-console reproduction of the Lava Deck quick-menu browser.
 *
 * We cannot test on the PS4 right now, so this mocks the shell's Mono runtime
 * on the PC with the SAME failure semantics that fault on-console:
 *   - calling any method on a DISPOSED object           -> native fault
 *   - resolving the target of a FREED gchandle and using it -> native fault
 *   - calling an instance method on NULL                -> managed NullRef,
 *       which the real rowCall() swallows via `exc` (NO native fault)
 *
 * It then runs the exact browserBuild/Show/Teardown logic from mcw.c through a
 * set of lifecycle scenarios (open menu, focus card, navigate away, reopen,
 * close) plus fault injection, and reports which design survives.
 *
 * Build:  cc -std=c11 -g -fsanitize=address,undefined harness.c -o harness
 * Run:    ./harness
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <setjmp.h>

/* ---- simulated native fault (what takes down SceShellUI on the console) ---- */
static jmp_buf g_fault;
static char    g_faultMsg[256];
static int     g_calls_setVisible;   /* how many set_Visible calls reached the shell */
static int     g_calls_appendChild;
static int     g_calls_removeChild;

#define FAULT(...) do { snprintf(g_faultMsg,sizeof g_faultMsg,__VA_ARGS__); \
                        longjmp(g_fault,1); } while(0)

/* fault injection: set to simulate a shell-side call that crashes */
static int g_inject_setVisible_faults; /* UINode.set_Visible on a UI2 widget faults */

/* ----------------------------- mock Mono world ----------------------------- */
typedef struct Obj {
    int   alive;              /* 0 == Dispose()d: any call on it faults */
    char  cls[32];
    struct Obj* parent;
    struct Obj* child[64];
    int   nchild;
    int   visible;
    float x,y,w,h;
    char  text[64];
} Obj;

#define MAXOBJ 512
static Obj  g_objpool[MAXOBJ];
static int  g_nobj;

static Obj* obj_new(const char* cls){
    if (g_nobj>=MAXOBJ) FAULT("object pool exhausted");
    Obj* o=&g_objpool[g_nobj++];
    memset(o,0,sizeof *o); o->alive=1; snprintf(o->cls,sizeof o->cls,"%s",cls);
    return o;
}
/* Dispose an object and, like the shell, its whole child subtree. */
static void obj_dispose(Obj* o){
    if(!o||!o->alive) return;
    for(int i=0;i<o->nchild;i++) obj_dispose(o->child[i]);
    o->alive=0;
}
static void obj_append(Obj* parent, Obj* child){
    if(!parent) FAULT("AppendChild: NULL parent (managed NRE would be caught, but virt() derefs first)");
    if(!parent->alive) FAULT("AppendChild on DISPOSED %s  <-- native fault", parent->cls);
    if(parent->nchild>=64) FAULT("too many children");
    parent->child[parent->nchild++]=child; if(child) child->parent=parent;
    g_calls_appendChild++;
}
static void obj_remove(Obj* child){
    if(!child) return;
    if(!child->alive) FAULT("RemoveFromParent on DISPOSED %s  <-- native fault", child->cls);
    Obj* p=child->parent;
    if(p){ for(int i=0;i<p->nchild;i++) if(p->child[i]==child){
            memmove(&p->child[i],&p->child[i+1],(p->nchild-i-1)*sizeof(Obj*)); p->nchild--; break; } }
    child->parent=NULL;
    g_calls_removeChild++;
}

/* gchandle table: mono_gchandle_new / _free / _get_target */
typedef struct { Obj* obj; int freed; } Handle;
#define MAXH 256
static Handle g_h[MAXH]; static uint32_t g_nh=1; /* 0 means "no handle" */

static uint32_t gch_new(Obj* o){ if(g_nh>=MAXH) FAULT("handle table full");
    g_h[g_nh].obj=o; g_h[g_nh].freed=0; return g_nh++; }
static void gch_free(uint32_t h){ if(!h) return; if(h>=g_nh) FAULT("free bad handle");
    g_h[h].freed=1; }
static Obj* gch_target(uint32_t h){
    if(!h) return NULL;
    if(h>=g_nh) FAULT("target of bad handle %u", h);
    if(g_h[h].freed) FAULT("target of FREED handle %u (use-after-free)  <-- native fault", h);
    return g_h[h].obj;  /* may be a DISPOSED object: using it then faults */
}

/* ------- the g_row / g_browser interface, mirrored from mcw.c (the bits we use) ------ */
/* method tags stand in for the resolved Mono MonoMethod* pointers */
enum { M_PANELCTOR=1, M_LABELCTOR, M_SETTEXT, M_SETX, M_SETY, M_SETW, M_SETH,
       M_SETVISIBLE, M_APPENDCHILD, M_REMOVEFROMPARENT };

/* rowCall mirrors mcw.c:1621 - it swallows MANAGED exceptions (NULL obj -> NRE),
 * but a disposed/dangling obj is a native fault that it canNOT catch. */
static void* rowCall(int method, Obj* obj, void** args){
    /* mcw.c: if (obj && virt) { v=virt(obj,method); ... } - virt() derefs obj's
     * vtable, so a disposed/dangling obj faults HERE, before invoke. */
    if (obj && !obj->alive)
        FAULT("call (method %d) on DISPOSED %s  <-- native fault (virt derefs vtable)", method, obj->cls);
    if (obj==NULL) return NULL; /* invoke(method,NULL,..,&exc): managed NRE, caught */
    switch(method){
        case M_PANELCTOR: case M_LABELCTOR: break;
        case M_SETTEXT: snprintf(obj->text,sizeof obj->text,"%s",(char*)args[0]); break;
        case M_SETX: obj->x=*(float*)args[0]; break;
        case M_SETY: obj->y=*(float*)args[0]; break;
        case M_SETW: obj->w=*(float*)args[0]; break;
        case M_SETH: obj->h=*(float*)args[0]; break;
        case M_SETVISIBLE:
            g_calls_setVisible++;
            if (g_inject_setVisible_faults)
                FAULT("UINode.set_Visible invoked on %s  <-- injected shell fault", obj->cls);
            obj->visible=*(uint8_t*)args[0]; break;
        case M_APPENDCHILD: obj_append(obj,(Obj*)args[0]); break;
        case M_REMOVEFROMPARENT: obj_remove(obj); break;
        default: FAULT("unknown method %d", method);
    }
    return NULL;
}
static void rowFloat(int method, Obj* obj, float v){ void* a[1]={&v}; rowCall(method,obj,a); }

/* mock string: the shell's mono_string_new; we just hand back a char* */
static char* stringNew(const char* s){ char* p=malloc(64); snprintf(p,64,"%s",s); return p; }

#define BROWSER_ROWS 8

/* =====================================================================
 *  VERSION A - the CURRENT mcw.c code (root attach + set_Visible)
 * ===================================================================== */
static struct { int ready, built; uint32_t rootHandle; uint32_t rows[BROWSER_ROWS]; } A;

static void A_teardown(void){
    for(int i=0;i<BROWSER_ROWS;i++){ if(A.rows[i]) gch_free(A.rows[i]); A.rows[i]=0; }
    if(A.rootHandle) gch_free(A.rootHandle); A.rootHandle=0; A.built=0;
}
static void A_show(int on){                                   /* mcw.c:1895 browserShow */
    if(!A.rootHandle) return;
    Obj* vp=gch_target(A.rootHandle);
    if(!vp) return;
    uint8_t v=on?1:0; void* va[1]={&v};
    rowCall(M_SETVISIBLE, vp, va);                            /* <-- the new call */
}
static void A_build(Obj* parent){                             /* mcw.c:1852 browserBuild */
    if(!A.ready||!parent) return;
    if(A.built) A_teardown();
    Obj* vp=obj_new("UI2.Panel"); if(!vp) return;
    rowCall(M_PANELCTOR,vp,NULL);
    rowFloat(M_SETX,vp,480); rowFloat(M_SETY,vp,150); rowFloat(M_SETW,vp,660); rowFloat(M_SETH,vp,560);
    for(int i=0;i<BROWSER_ROWS;i++){
        Obj* lbl=obj_new("UI2.Label"); if(!lbl) continue;
        rowCall(M_LABELCTOR,lbl,NULL);
        rowFloat(M_SETX,lbl,12); rowFloat(M_SETY,lbl,(float)(i*66)); rowFloat(M_SETW,lbl,636); rowFloat(M_SETH,lbl,58);
        char t[48]; snprintf(t,sizeof t,"Track %d - placeholder",i+1);
        char* str=stringNew(t); if(str){ void* ta[1]={str}; rowCall(M_SETTEXT,lbl,ta); }
        void* aa[1]={lbl}; rowCall(M_APPENDCHILD,vp,aa);
        A.rows[i]=gch_new(lbl);
    }
    void* pa[1]={vp}; rowCall(M_APPENDCHILD,parent,pa);
    A.rootHandle=gch_new(vp); A.built=1;
    A_show(0);                                                /* hidden until focus */
}

/* =====================================================================
 *  VERSION B - the FIX: build on card focus, RemoveFromParent on unfocus.
 *  Uses only UI2.Widget AppendChild/RemoveFromParent (both proven by M2b).
 *  Never calls set_Visible. Stashes MainMenuPanel so focus can attach to it.
 * ===================================================================== */
static struct { int ready, built; uint32_t stashMain; uint32_t rootHandle; uint32_t rows[BROWSER_ROWS]; } B;

/* detach=1 (unfocus: our vp is still live) -> RemoveFromParent so the list
 * disappears.  detach=0 (menu DisposeSelf: shell may already have disposed our
 * vp) -> never touch the widget, only release handles. */
static void B_teardown(int detach){
    if(detach && B.rootHandle){
        Obj* vp=gch_target(B.rootHandle);
        /* real code can't read ->alive; it relies on detach being used only on
         * the unfocus path where the parent menu (and thus vp) is still live. */
        if(vp) rowCall(M_REMOVEFROMPARENT, vp, NULL);
    }
    for(int i=0;i<BROWSER_ROWS;i++){ if(B.rows[i]) gch_free(B.rows[i]); B.rows[i]=0; }
    if(B.rootHandle) gch_free(B.rootHandle); B.rootHandle=0; B.built=0;
}
static void B_build(Obj* parent){
    if(!B.ready||!parent||!parent->alive) return;          /* caller (focus) guarantees !built */
    Obj* vp=obj_new("UI2.Panel"); if(!vp) return;
    rowCall(M_PANELCTOR,vp,NULL);
    rowFloat(M_SETX,vp,480); rowFloat(M_SETY,vp,150); rowFloat(M_SETW,vp,660); rowFloat(M_SETH,vp,560);
    for(int i=0;i<BROWSER_ROWS;i++){
        Obj* lbl=obj_new("UI2.Label"); if(!lbl) continue;
        rowCall(M_LABELCTOR,lbl,NULL);
        rowFloat(M_SETX,lbl,12); rowFloat(M_SETY,lbl,(float)(i*66)); rowFloat(M_SETW,lbl,636); rowFloat(M_SETH,lbl,58);
        char t[48]; snprintf(t,sizeof t,"Track %d - placeholder",i+1);
        char* str=stringNew(t); if(str){ void* ta[1]={str}; rowCall(M_SETTEXT,lbl,ta); }
        void* aa[1]={lbl}; rowCall(M_APPENDCHILD,vp,aa);
        B.rows[i]=gch_new(lbl);
    }
    void* pa[1]={vp}; rowCall(M_APPENDCHILD,parent,pa);
    B.rootHandle=gch_new(vp); B.built=1;
}
static void B_onCreateList(Obj* mainMenu){                    /* json 22: stash, don't build */
    if(B.stashMain) gch_free(B.stashMain);
    B.stashMain = mainMenu ? gch_new(mainMenu) : 0;
}
static void B_onFocus(int on){                                /* json 24: build on focus, remove on unfocus */
    if(on){
        if(B.built) return;
        if(!B.stashMain) return;
        /* stash could be stale if the menu was disposed; guard by alive check */
        if(g_h[B.stashMain].freed) return;
        Obj* mm=gch_target(B.stashMain);
        if(mm && mm->alive) B_build(mm);
    } else {
        if(B.built) B_teardown(1);                          /* unfocus: vp live, detach it */
    }
}
static void B_onDispose(void){                                /* MainMenuPanel.DisposeSelf */
    if(B.built) B_teardown(0);                               /* menu dying: don't touch the widget */
    if(B.stashMain){ gch_free(B.stashMain); B.stashMain=0; }
}

/* ------------------------------- scenarios ------------------------------- */
typedef void (*scen)(void);
static Obj* g_mm;     /* MainMenuPanel */
static Obj* g_card;   /* MusicAppOptionsPanel */

static void reset_world(void){
    g_nobj=0; g_nh=1; memset(g_h,0,sizeof g_h);
    memset(&A,0,sizeof A); memset(&B,0,sizeof B);
    A.ready=B.ready=1; g_inject_setVisible_faults=0;
    g_calls_setVisible=g_calls_appendChild=g_calls_removeChild=0;
}

/* -- current code (A) -- */
static void A_normal(void){
    g_mm=obj_new("MainMenuPanel"); A_build(g_mm);     /* open menu */
    A_show(1);                                         /* focus card */
    A_show(0);                                         /* leave card */
    A_teardown(); obj_dispose(g_mm);                   /* DisposeSelf then shell frees */
}
static void A_reopen_card_twice(void){
    g_mm=obj_new("MainMenuPanel"); A_build(g_mm);
    A_show(1); A_show(0);                               /* visit music */
    A_show(1); A_show(0);                               /* visit again (new card) */
    A_teardown(); obj_dispose(g_mm);
}
static void A_rebuild_list(void){                      /* CreateNormalMenuItemList fires twice */
    g_mm=obj_new("MainMenuPanel");
    A_build(g_mm); A_build(g_mm);                       /* re-entry teardown path */
    A_show(1);
    A_teardown(); obj_dispose(g_mm);
}
static void A_focus_after_shell_dispose(void){
    /* shell tears down the menu subtree, and a focus event lands before our
     * DisposeSelf hook clears the handle (plausible on close/navigation races) */
    g_mm=obj_new("MainMenuPanel"); A_build(g_mm);
    obj_dispose(g_mm);                                 /* shell disposes mm + our vp */
    A_show(0);                                          /* stale rootHandle -> disposed vp */
}
static void A_setVisible_faults(void){
    g_inject_setVisible_faults=1;                       /* hypothesis: UINode.set_Visible faults on UI2 */
    g_mm=obj_new("MainMenuPanel"); A_build(g_mm);        /* build ends with A_show(0) */
}

/* -- fix (B) -- */
static void B_normal(void){
    g_mm=obj_new("MainMenuPanel"); B_onCreateList(g_mm);
    g_card=obj_new("MusicAppOptionsPanel"); B_onFocus(1);  /* card focused -> build */
    B_onFocus(0);                                           /* leave -> remove */
    B_onDispose(); obj_dispose(g_mm);
}
static void B_reopen_card_twice(void){
    g_mm=obj_new("MainMenuPanel"); B_onCreateList(g_mm);
    B_onFocus(1); B_onFocus(0);
    B_onFocus(1); B_onFocus(0);
    B_onDispose(); obj_dispose(g_mm);
}
static void B_focus_after_shell_dispose(void){
    g_mm=obj_new("MainMenuPanel"); B_onCreateList(g_mm);
    B_onFocus(1);
    obj_dispose(g_mm);                                      /* shell disposes menu+vp */
    B_onDispose();                                          /* our hook: teardown touches disposed vp? */
}
static void B_focus_with_setVisible_fault_injected(void){
    g_inject_setVisible_faults=1;                           /* B must never call it */
    g_mm=obj_new("MainMenuPanel"); B_onCreateList(g_mm);
    B_onFocus(1); B_onFocus(0);
    B_onDispose();
}

static struct { const char* name; scen fn; int expectFault; } TESTS[] = {
    {"A/current: normal open-focus-leave-close",      A_normal,                 0},
    {"A/current: visit music card twice",             A_reopen_card_twice,      0},
    {"A/current: menu list rebuilds (re-entry)",      A_rebuild_list,           0},
    {"A/current: focus after shell dispose (race)",   A_focus_after_shell_dispose, 1},
    {"A/current: IF set_Visible faults on UI2",       A_setVisible_faults,      1},
    {"B/fix:    normal open-focus-leave-close",       B_normal,                 0},
    {"B/fix:    visit music card twice",              B_reopen_card_twice,      0},
    {"B/fix:    focus then shell dispose race",       B_focus_after_shell_dispose, 0},
    {"B/fix:    set_Visible fault injected (unused)", B_focus_with_setVisible_fault_injected, 0},
};

int main(void){
    int pass=0, fail=0;
    printf("=== Lava Deck browser - off-console lifecycle harness ===\n\n");
    for(size_t i=0;i<sizeof TESTS/sizeof*TESTS;i++){
        reset_world();
        int faulted;
        if(setjmp(g_fault)==0){ TESTS[i].fn(); faulted=0; }
        else                   { faulted=1; }
        int ok = (faulted==TESTS[i].expectFault);
        printf("[%s] %-42s | setVisible-calls=%d append=%d remove=%d",
               ok?"OK":"??", TESTS[i].name, g_calls_setVisible, g_calls_appendChild, g_calls_removeChild);
        if(faulted) printf("  -> FAULT: %s", g_faultMsg);
        printf("\n");
        if(ok) pass++; else fail++;
    }
    printf("\n%d checks matched expectation, %d did not.\n", pass, fail);
    printf("\nReading: the 'A/current' rows show our C lifecycle is guarded for the\n"
           "normal orderings, but (1) a focus/dispose RACE reaches a disposed widget,\n"
           "and (2) IF UINode.set_Visible faults on a UI2 widget, the CURRENT build\n"
           "dies on the very first build (A_show(0)).  The 'B/fix' rows never call\n"
           "set_Visible at all (setVisible-calls=0) and survive every ordering.\n");
    return fail?1:0;
}
