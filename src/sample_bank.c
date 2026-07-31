#include "sample_bank.h"

#include <stdlib.h>
#include <string.h>

#define BANK_HEADER_SIZE 64
#define BANK_ENTRY_SIZE 64
#define BANK_ENTRIES_OFFSET 64
#define BANK_DATA_OFFSET (BANK_ENTRIES_OFFSET \
                          + BANK_ENTRY_SIZE * SAMPLE_BANK_MAX_ENTRIES)
#define BANK_FORMAT_VERSION 1

static uint32_t read_u32_le(const uint8_t *bytes)
{
    return (uint32_t)bytes[0]
         | ((uint32_t)bytes[1] << 8)
         | ((uint32_t)bytes[2] << 16)
         | ((uint32_t)bytes[3] << 24);
}

static void set_error(SampleBank *bank, const char *message)
{
    snprintf(bank->error, sizeof(bank->error), "%s", message);
}

uint32_t sample_bank_crc32(const uint8_t *bytes, size_t length)
{
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    for (size_t index = 0; index < length; ++index) {
        crc ^= bytes[index];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1)
                ^ ((crc & 1U) ? UINT32_C(0xEDB88320) : 0U);
    }
    return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *bytes,
                             size_t length)
{
    for (size_t index = 0; index < length; ++index) {
        crc ^= bytes[index];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc >> 1)
                ^ ((crc & 1U) ? UINT32_C(0xEDB88320) : 0U);
    }
    return crc;
}

static bool valid_sample_rate(uint32_t sample_rate)
{
    return sample_rate == 16384U
        || sample_rate == 32000U
        || sample_rate == 48000U;
}

static bool read_at(SampleBank *bank, uint32_t offset,
                    void *destination, size_t length)
{
    if ((uint64_t)offset + length > bank->file_size)
        return false;
    return fseek(bank->file, (long)offset, SEEK_SET) == 0
        && fread(destination, 1, length, bank->file) == length;
}

static bool parse_bank(SampleBank *bank)
{
    uint8_t header[BANK_DATA_OFFSET];
    if (bank->file_size < BANK_DATA_OFFSET) {
        set_error(bank, "BAD FILE SIZE");
        return false;
    }
    if (!read_at(bank, 0, header, sizeof(header))) {
        set_error(bank, "HEADER READ FAILED");
        return false;
    }

    bank->capacity = read_u32_le(header + 12);
    bank->sample_count = read_u32_le(header + 16);
    bank->used_bytes = read_u32_le(header + 20);
    bank->sample_rate = read_u32_le(header + 24);
    if (memcmp(header, "NDSGRN01", 8) != 0
            || read_u32_le(header + 8) != BANK_FORMAT_VERSION
            || bank->capacity < BANK_DATA_OFFSET
            || bank->capacity > bank->file_size
            || bank->used_bytes < BANK_DATA_OFFSET
            || bank->used_bytes > bank->capacity
            || bank->sample_count < 1
            || bank->sample_count > SAMPLE_BANK_MAX_ENTRIES
            || !valid_sample_rate(bank->sample_rate)
            || read_u32_le(header + 28) != BANK_ENTRY_SIZE
            || read_u32_le(header + 32) != SAMPLE_BANK_MAX_ENTRIES
            || read_u32_le(header + 36) != BANK_DATA_OFFSET) {
        set_error(bank, "INVALID NDSGRN01");
        return false;
    }

    for (uint32_t index = 0; index < bank->sample_count; ++index) {
        const uint8_t *entry = header + BANK_ENTRIES_OFFSET
                             + index * BANK_ENTRY_SIZE;
        SampleBankEntry *destination = &bank->entries[index];
        memcpy(destination->name, entry, SAMPLE_BANK_NAME_SIZE);
        destination->name[SAMPLE_BANK_NAME_SIZE] = '\0';
        destination->offset = read_u32_le(entry + SAMPLE_BANK_NAME_SIZE);
        destination->byte_length = read_u32_le(
            entry + SAMPLE_BANK_NAME_SIZE + 4);
        destination->crc32 = read_u32_le(
            entry + SAMPLE_BANK_NAME_SIZE + 8);
        if (destination->name[0] == '\0'
                || destination->byte_length < sizeof(int16_t)
                || (destination->byte_length & 1U) != 0
                || destination->offset < BANK_DATA_OFFSET
                || destination->offset > bank->used_bytes
                || destination->byte_length
                   > bank->used_bytes - destination->offset) {
            set_error(bank, "INVALID ENTRY");
            return false;
        }
    }
    bank->error[0] = '\0';
    return true;
}

bool sample_bank_open(SampleBank *bank, const char *path)
{
    memset(bank, 0, sizeof(*bank));
    bank->file = fopen(path, "rb");
    if (bank->file == NULL) {
        set_error(bank, "OPEN FAILED");
        return false;
    }
    if (fseek(bank->file, 0, SEEK_END) != 0) {
        set_error(bank, "SIZE FAILED");
        sample_bank_close(bank);
        return false;
    }
    long file_size = ftell(bank->file);
    if (file_size < 0 || (uint64_t)file_size > UINT32_MAX) {
        set_error(bank, "BAD FILE SIZE");
        sample_bank_close(bank);
        return false;
    }
    bank->file_size = (uint32_t)file_size;
    if (!parse_bank(bank)) {
        sample_bank_close(bank);
        return false;
    }
    return true;
}

static void analyse_waveform(LoadedSample *sample)
{
    for (uint32_t column = 0; column < SAMPLE_WAVEFORM_COLUMNS; ++column) {
        uint32_t start = (uint32_t)(((uint64_t)column
            * sample->sample_count) / SAMPLE_WAVEFORM_COLUMNS);
        uint32_t end = (uint32_t)(((uint64_t)(column + 1U)
            * sample->sample_count) / SAMPLE_WAVEFORM_COLUMNS);
        if (end <= start)
            end = start + 1U;
        if (end > sample->sample_count)
            end = sample->sample_count;
        int16_t minimum = 32767;
        int16_t maximum = -32768;
        for (uint32_t index = start; index < end; ++index) {
            if (sample->samples[index] < minimum)
                minimum = sample->samples[index];
            if (sample->samples[index] > maximum)
                maximum = sample->samples[index];
        }
        sample->waveform_min[column] = minimum;
        sample->waveform_max[column] = maximum;
    }
}

static bool verify_entry(SampleBank *bank, const SampleBankEntry *entry)
{
    uint8_t buffer[4096];
    uint32_t remaining = entry->byte_length;
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    if (fseek(bank->file, (long)entry->offset, SEEK_SET) != 0)
        return false;
    while (remaining > 0) {
        size_t amount = remaining < sizeof(buffer)
            ? (size_t)remaining : sizeof(buffer);
        if (fread(buffer, 1, amount, bank->file) != amount)
            return false;
        crc = crc32_update(crc, buffer, amount);
        remaining -= (uint32_t)amount;
    }
    return (crc ^ UINT32_C(0xFFFFFFFF)) == entry->crc32;
}

bool sample_bank_load_into(SampleBank *bank, uint32_t index,
                           LoadedSample *sample)
{
    uint8_t buffer[4096];
    if (bank == NULL || bank->file == NULL || sample == NULL
            || sample->samples == NULL || index >= bank->sample_count)
        return false;
    const SampleBankEntry *entry = &bank->entries[index];
    uint32_t required = entry->byte_length / sizeof(int16_t);
    if (required > sample->capacity || !verify_entry(bank, entry)
            || fseek(bank->file, (long)entry->offset, SEEK_SET) != 0)
        return false;

    uint32_t output_index = 0;
    uint32_t remaining = entry->byte_length;
    while (remaining > 0) {
        size_t amount = remaining < sizeof(buffer)
            ? (size_t)remaining : sizeof(buffer);
        if (fread(buffer, 1, amount, bank->file) != amount)
            return false;
        for (size_t byte = 0; byte < amount; byte += 2U) {
            uint16_t value = (uint16_t)buffer[byte]
                           | (uint16_t)((uint16_t)buffer[byte + 1U] << 8);
            sample->samples[output_index++] = (int16_t)value;
        }
        remaining -= (uint32_t)amount;
    }

    sample->sample_count = required;
    sample->sample_rate = bank->sample_rate;
    snprintf(sample->name, sizeof(sample->name), "%s", entry->name);
    analyse_waveform(sample);
    return true;
}

bool sample_bank_load(SampleBank *bank, uint32_t index,
                      LoadedSample *sample)
{
    memset(sample, 0, sizeof(*sample));
    if (bank == NULL || bank->file == NULL || index >= bank->sample_count)
        return false;
    sample->capacity = bank->entries[index].byte_length / sizeof(int16_t);
    sample->samples = malloc((size_t)sample->capacity
                             * sizeof(*sample->samples));
    if (sample->samples == NULL
            || !sample_bank_load_into(bank, index, sample)) {
        loaded_sample_free(sample);
        return false;
    }
    return true;
}

uint32_t sample_bank_largest_sample_count(const SampleBank *bank)
{
    uint32_t largest = 0;
    if (bank == NULL)
        return 0;
    for (uint32_t index = 0; index < bank->sample_count; ++index) {
        uint32_t count = bank->entries[index].byte_length / sizeof(int16_t);
        if (count > largest)
            largest = count;
    }
    return largest;
}

void sample_bank_close(SampleBank *bank)
{
    if (bank->file != NULL)
        fclose(bank->file);
    bank->file = NULL;
}

void loaded_sample_free(LoadedSample *sample)
{
    free(sample->samples);
    memset(sample, 0, sizeof(*sample));
}
