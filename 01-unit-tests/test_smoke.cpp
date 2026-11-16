// Ovo je samo probni test koji proverava da su GoogleTest i cJSON ispravno povezani.
#include <gtest/gtest.h>
#include "cJSON.h"

TEST(Smoke, ParsiraJednostavanObjekat) {
    cJSON *json = cJSON_Parse("{\"ime\": \"Milica\", \"godine\": 23}");
    ASSERT_NE(json, nullptr);

    cJSON *ime = cJSON_GetObjectItemCaseSensitive(json, "ime");
    ASSERT_TRUE(cJSON_IsString(ime));
    EXPECT_STREQ(ime->valuestring, "Milica");

    cJSON *godine = cJSON_GetObjectItemCaseSensitive(json, "godine");
    ASSERT_TRUE(cJSON_IsNumber(godine));
    EXPECT_EQ(godine->valueint, 23);

    cJSON_Delete(json);
}