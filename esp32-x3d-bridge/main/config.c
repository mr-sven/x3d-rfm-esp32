
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_spiffs.h"

#include "cJSON.h"
#include "config.h"
#include "x3d_handler.h"

static const char *TAG = "CONF";

esp_err_t config_init(void)
{
    ESP_LOGI(TAG, "Initializing SPIFFS");

    esp_vfs_spiffs_conf_t conf = {
            .base_path              = "/spiffs",
            .partition_label        = NULL,
            .max_files              = 5,
            .format_if_mount_failed = true,
    };

    // Use settings defined above to initialize and mount SPIFFS filesystem.
    // Note: esp_vfs_spiffs_register is an all-in-one convenience function.
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK)
    {
        return ret;
    }

    ret = esp_spiffs_check(conf.partition_label);
    if (ret != ESP_OK)
    {
        return ret;
    }

    size_t total = 0, used = 0;
    ret = esp_spiffs_info(conf.partition_label, &total, &used);
    if (ret != ESP_OK)
    {
        return ret;
    }
    return ESP_OK;
}

int profile_id_from_string(const char *string)
{
    for (int i = 0; i < x3d_profile_count; i++)
    {
        if (strcmp(x3d_profile_list[i], string) == 0)
        {
            return i;
        }
    }
    return -1;
}

void parse_x3d_rm_config(const cJSON *rm)
{
    // cleanup
    x3d_rm_net_count = 0;
    if (x3d_rm_net_list != NULL)
    {
        free(x3d_rm_net_list);
    }
    x3d_rm_net_list = NULL;

    // load net object
    const cJSON *net_list = cJSON_GetObjectItemCaseSensitive(rm, "net");
    if (!cJSON_IsObject(net_list))
    {
        return;
    }

    // walk valid net ids from 4 to 13 (0x84 to 0x8d)
    for (int net_idx = 4; net_idx < 14; net_idx++)
    {
        char id_buf[5];
        snprintf(id_buf, sizeof(id_buf), "%d", net_idx);

        // load net object, if not exists, end process
        const cJSON *net = cJSON_GetObjectItemCaseSensitive(net_list, id_buf);
        if (!cJSON_IsArray(net))
        {
            break;
        }

        // allocate memory
        if (x3d_rm_net_list == NULL)
        {
            x3d_rm_net_list = calloc(1, sizeof(x3d_rm_net_t));
        }
        else
        {
            x3d_rm_net_list = realloc(x3d_rm_net_list, sizeof(x3d_rm_net_t) * (x3d_rm_net_count + 1));
        }

        // reset net data
        int profile_idx                               = 0;
        x3d_rm_net_list[x3d_rm_net_count].device_mask = 0;

        // walk profile list
        const cJSON *profile;
        cJSON_ArrayForEach(profile, net)
        {
            // parse profile
            if (cJSON_IsString(profile) && (profile->valuestring != NULL))
            {
                x3d_rm_net_list[x3d_rm_net_count].profile_list[profile_idx] = profile_id_from_string(profile->valuestring);
                if (x3d_rm_net_list[x3d_rm_net_count].profile_list[profile_idx] >= 0)
                {
                    x3d_rm_net_list[x3d_rm_net_count].device_mask |= 1 << profile_idx;
                }
            }
            profile_idx++;
            // exit if profile exeed 16
            if (profile_idx == 16)
            {
                break;
            }
        }

        // reset remaining profiles
        while (profile_idx < 16)
        {
            x3d_rm_net_list[x3d_rm_net_count].profile_list[profile_idx] = -1;
            profile_idx++;
        }
        x3d_rm_net_count++;
    }
}

esp_err_t config_load(void)
{
    FILE *f = fopen("/spiffs/config.json", "r");
    if (f == NULL)
    {
        return ESP_ERR_NOT_FOUND;
    }

    // read the file contents into a string
    char buffer[10240];
    fread(buffer, 1, sizeof(buffer), f);
    fclose(f);

    // parse the JSON data
    cJSON *json = cJSON_Parse(buffer);
    if (json == NULL)
    {
        const char *error_ptr = cJSON_GetErrorPtr();
        if (error_ptr != NULL)
        {
            ESP_LOGE(TAG, "Error: %s\n", error_ptr);
        }
        cJSON_Delete(json);
        return ESP_ERR_INVALID_ARG;
    }

    const cJSON *rm = cJSON_GetObjectItemCaseSensitive(json, "rm");
    if (cJSON_IsObject(rm))
    {
        parse_x3d_rm_config(rm);
    }

    cJSON_Delete(json);
    return ESP_OK;
}
