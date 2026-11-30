#ifndef DODEV_V2_ABI_H
#define DODEV_V2_ABI_H
#include <stddef.h>
#include <stdint.h>
#if defined(_WIN32)
#define DODEV2_EXPORT __declspec(dllexport)
#else
#define DODEV2_EXPORT __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define DODEV2_ABI 2u
typedef uint64_t Dodev2View;
typedef struct Dodev2Host Dodev2Host;
/* All functions are UI-thread-only. Input strings are UTF-8, borrowed for the
 * duration of the call; host copies registrations. No exceptions across ABI.
 * Return 1 on success, 0 on failure; handles 0 indicate failure. */
typedef int (*Dodev2Action)(void *, Dodev2View);
typedef int (*Dodev2Factory)(void *, Dodev2View);
typedef int (*Dodev2Event)(void *, const char *, const char *);
/* Worker must not call any host function. Completion and destroy run on the
 * host thread; cancellation is a thread-safe predicate. */
typedef int (*Dodev2Cancelled)(void *);
typedef void (*Dodev2JobWork)(void *, Dodev2Cancelled, void *);
typedef int (*Dodev2JobFinish)(void *, int);
typedef void (*Dodev2JobDestroy)(void *);
enum Dodev2Location {
  DODEV2_WORKSPACE = 1,
  DODEV2_EDITOR,
  DODEV2_OUTPUT,
  DODEV2_SETTINGS
};
enum Dodev2Control {
  DODEV2_LABEL = 1,
  DODEV2_TEXT_FIELD,
  DODEV2_BUTTON,
  DODEV2_TEXT_VIEWER,
  DODEV2_CHECKBOX,
  DODEV2_COLOR,
  DODEV2_TABLE,
  DODEV2_TEXT_AREA,
  DODEV2_PASSWORD,
  DODEV2_HTML,
  DODEV2_IMAGE,
  DODEV2_CHOICE,
  DODEV2_STATUS_FIELD,
  DODEV2_SAVE_PATH
};
enum Dodev2Scope { DODEV2_GLOBAL = 1, DODEV2_PROJECT };
struct Dodev2Host {
  uint32_t abi, size;
  void *context;
  int (*command)(void *, const char *, const char *, Dodev2Action, void *);
  int (*menu)(void *, const char *, const char *);
  int (*shortcut)(void *, const char *, const char *);
  int (*setting)(void *, const char *, const char *, const char *,
                 const char *);
  int (*factory)(void *, const char *, const char *, int, Dodev2Factory,
                 void *);
  Dodev2View (*open)(void *, const char *, int);
  int (*control)(void *, Dodev2View, int, const char *, const char *,
                 const char *, const char *);
  int (*set_value)(void *, Dodev2View, const char *, const char *);
  /* Returned strings are copied by caller before next API call. */
  const char *(*value)(void *, Dodev2View, const char *);
  const char *(*get_setting)(void *, const char *);
  int (*set_setting)(void *, const char *, const char *);
  const char *(*metadata)(void *, const char *);
  const char *(*storage_path)(void *, int, const char *, const char *);
  int (*subscribe)(void *, const char *, Dodev2Event, void *);
  void (*log)(void *, const char *);
  int (*replace_document)(void *, const char *);
  /* Optional additive V2 job extensions. Takes ownership only on success. */
  int (*submit_job)(void *, Dodev2View, Dodev2JobWork, Dodev2JobFinish,
                    Dodev2JobDestroy, void *);
  int (*cancel_jobs)(void *, Dodev2View);
  int (*jobs_pending)(void *, Dodev2View);
  /* Optional additive extensions, guarded by size. */
  int (*focus_output)(void *, Dodev2View);
  int (*link_output)(void *, Dodev2View, Dodev2View);
  /* Synchronous completion response: only during editor.completion_requested.
   * Items are UTF-8 identifier strings, copied by the host. No GUI dependency.
   */
  int (*publish_completions)(void *, const char *const *, size_t);
};
typedef struct Dodev2Plugin {
  uint32_t abi, size;
  void *(*create)(const Dodev2Host *);
  int (*load)(void *);
  void (*unload)(void *);
  void (*destroy)(void *);
} Dodev2Plugin;
typedef const Dodev2Plugin *(*Dodev2Entry)(void);
#ifdef __cplusplus
}
#endif
#endif
