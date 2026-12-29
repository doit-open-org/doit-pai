#include "resource_manager.h"

#include "string.h"

typedef struct _mgr_node {
  const char *name;
  void *ptr;

  struct _mgr_node *next;
} _mgr_node_t;

_mgr_node_t *__node_find_for_name(_mgr_node_t *list, const char *name) {
  _mgr_node_t *node_p = NULL;

  if (NULL == list || NULL == name) {
    return NULL;
  }

  for (node_p = list->next; node_p != NULL; node_p = node_p->next) {
    if (node_p->name != NULL && strcmp(node_p->name, name) == 0) {
      return node_p;
    }
  }
  return NULL;
}

bool __node_add(_mgr_node_t *list, _mgr_node_t *node) {
  _mgr_node_t *node_p = NULL;

  if (NULL == list || NULL == node) {
    return false;
  }

  node->next = NULL;

  node_p = list;
  while (node_p->next) {
    node_p = node_p->next;
  }
  node_p->next = node;

  return true;
}

bool __node_del_for_name(_mgr_node_t *list, const char *name) {

  _mgr_node_t *node_p = NULL;
  _mgr_node_t *last_node_p = NULL;

  if (NULL == list || NULL == name) {
    return false;
  }

  node_p = list->next;
  while (node_p) {
    if (node_p->name == NULL || strcmp(node_p->name, name) != 0) {
      last_node_p = node_p;
      node_p = node_p->next;
    } else {
      _mgr_node_t *del_node_p = node_p;
      if (last_node_p) {
        last_node_p->next = node_p->next;
        node_p = node_p->next;
        RM_FREE(del_node_p);
      } else {
        list->next = node_p->next;
        node_p = node_p->next;
        RM_FREE(del_node_p);
      }
      return true;
    }
  }

  return false;
}

rescoure_manager_t resource_manager_create(void) {
  _mgr_node_t *list = (_mgr_node_t *)RM_MALLOC(sizeof(_mgr_node_t));
  if (list == NULL) {
    RM_LOG_ERROR("Resource manager alloc error\n");
    return NULL;
  }

  list->name = NULL;
  list->ptr = NULL;
  list->next = NULL;

  return (rescoure_manager_t)list;
}

bool rm_add_rescoure(rescoure_manager_t rm, const char *name, void *ptr) {
  _mgr_node_t *node_p = NULL;
  _mgr_node_t *list = (_mgr_node_t *)rm;

  if (NULL == list) {
    RM_LOG_ERROR("Resource manager is NULL\n");
    return false;
  }

  if (NULL == name) {
    RM_LOG_ERROR("name is NULL\n");
    return false;
  }

  if (__node_find_for_name(list, name) != NULL) {
    RM_LOG_WARN("Resource: %s was register", name);
    return false;
  }

  node_p = (_mgr_node_t *)RM_MALLOC(sizeof(_mgr_node_t));
  if (NULL == node_p) {
    RM_LOG_ERROR("Resource node alloc error\n");
    return false;
  }

  node_p->name = (const char *)RM_MALLOC(strlen(name) + 1);
  if (NULL == node_p->name) {
    RM_LOG_ERROR("Resource name alloc error\n");
    RM_FREE(node_p);
    return false;
  }
  size_t name_len = strlen(name);
  strncpy((char *)node_p->name, name, name_len + 1);
  ((char *)node_p->name)[name_len] = '\0';
  node_p->ptr = ptr;

  __node_add(list, node_p);

  return true;
}

bool rm_remove_rescoure(rescoure_manager_t rm, const char *name) {
  _mgr_node_t *list = (_mgr_node_t *)rm;

  if (NULL == list) {
    RM_LOG_ERROR("Resource manager is NULL\n");
    return false;
  }

  if (NULL == name) {
    RM_LOG_ERROR("name is NULL\n");
    return false;
  }

  if (__node_del_for_name(list, name) == false) {
    RM_LOG_WARN("Resource: %s was not found", name);
    return false;
  }

  return true;
}

void *rm_get_rescoure(rescoure_manager_t rm, const char *name) {
  _mgr_node_t *node_p = NULL;
  _mgr_node_t *list = (_mgr_node_t *)rm;

  if (NULL == list) {
    RM_LOG_ERROR("Resource manager is NULL\n");
    return NULL;
  }

  if (NULL == name) {
    RM_LOG_ERROR("name is NULL\n");
    return NULL;
  }

  node_p = __node_find_for_name(list, name);

  if (NULL == node_p) {
    RM_LOG_WARN("Resource: %s was not found, return default", name);
    return list->ptr;
  }
  return node_p->ptr;
}

bool rm_set_default(rescoure_manager_t rm, void *ptr) {
  _mgr_node_t *list = (_mgr_node_t *)rm;

  if (NULL == list) {
    RM_LOG_ERROR("Resource manager is NULL\n");
    return false;
  }

  list->ptr = ptr;

  return true;
}
