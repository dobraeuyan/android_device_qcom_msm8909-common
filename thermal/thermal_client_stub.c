#include <stdatomic.h>
#include <stddef.h>

static atomic_int s_next_handle = 1;

int thermal_client_register_callback(char *client_name,
                                     int (*callback)(int, void *, void *),
                                     void *data) {
    (void)client_name;
    (void)callback;
    (void)data;
    int handle = atomic_fetch_add(&s_next_handle, 1);
    if (handle <= 0) {
        atomic_store(&s_next_handle, 2);
        return 1;
    }
    return handle;
}

void thermal_client_unregister_callback(int client_cb_handle) {
    (void)client_cb_handle;
}

int thermal_client_request(char *client_name, int req_data) {
    (void)client_name;
    (void)req_data;
    return 0;
}

int thermal_client_config_query(char *algo_type, void **configs) {
    (void)algo_type;
    if (configs != NULL)
        *configs = NULL;
    return 0;
}

int thermal_client_config_set(void *configs, unsigned int config_size) {
    (void)configs;
    (void)config_size;
    return 0;
}

void thermal_client_config_cleanup(void *configs, unsigned int config_size) {
    (void)configs;
    (void)config_size;
}
