#include <stdio.h>
#include <stdlib.h>
#include "oxii_parse_json.h"

void oxii_cron_job_list_init(struct cron_job_list *list)
{
    if (list == NULL) return;
    STAILQ_INIT(list);
}

void oxii_cron_job_add(struct cron_job_list *list, oxii_cron_job_t *job)
{
    if (list == NULL || job == NULL) return;

    // Kiểm tra xem job có index này đã tồn tại chưa
    oxii_cron_job_t *existing = oxii_cron_job_find(list, job->index);
    if (existing != NULL) {
        // Nếu action = 3, xóa job này
        if (job->action == 3) {
            STAILQ_REMOVE(list, existing, oxii_cron_job, entries);
            free(existing);
        } else {
            // Cập nhật job hiện có
            existing->action = job->action;
            existing->schedule = job->schedule;
            for (int i = 0; i < MAX_BUTTONS; i++) {
                existing->buttons[i] = job->buttons[i];
            }
        }
    } else if (job->action != 3) {
        // Chỉ thêm mới nếu action khác 0
        oxii_cron_job_t *new_job = (oxii_cron_job_t *)malloc(sizeof(oxii_cron_job_t));
        if (new_job != NULL) {
            *new_job = *job;
            // Thêm vào cuối danh sách để duy trì thứ tự
            STAILQ_INSERT_TAIL(list, new_job, entries);
        }
    }
}

void oxii_cron_job_remove(struct cron_job_list *list, uint8_t index)
{
    if (list == NULL) return;

    oxii_cron_job_t *job;
    STAILQ_FOREACH(job, list, entries) {
        if (job->index == index) {
            STAILQ_REMOVE(list, job, oxii_cron_job, entries);
            free(job);
            break;
        }
    }
}

oxii_cron_job_t* oxii_cron_job_find(struct cron_job_list *list, uint8_t index)
{
    if (list == NULL) return NULL;

    oxii_cron_job_t *job;
    STAILQ_FOREACH(job, list, entries) {
        if (job->index == index) {
            return job;
        }
    }
    return NULL;
}

void oxii_cron_job_print_list(struct cron_job_list *list)
{
    if (list == NULL) return;

    printf("\n=== Cron Job List ===\n");
    oxii_cron_job_t *job;
    STAILQ_FOREACH(job, list, entries) {
        printf("\nCron Job #%d:\n", job->index);
        oxii_print_cron_job_data(job);
    }
    printf("===================\n\n");
} 