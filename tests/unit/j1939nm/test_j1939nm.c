/**
 * @file test_j1939nm.c
 * @brief Unit tests for J1939 Network Management module
 * @version 1.0.0
 * @date 2026-04-28
 * @author Shanghai Yule Electronics Technology Co., Ltd.
 */

// @tests src/bsw/services/j1939nm/src/J1939Nm.c  @tests src/bsw/services/j1939nm/include/J1939Nm.h

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <cmocka.h>

#include "J1939Nm.h"

/* Test Configuration */
#define TEST_CHANNEL    (0U)
#define TEST_NAME       (0x00017D1000000000ULL)
#define TEST_ADDRESS    (0x80U)

/* Mock for Det_ReportError */
uint8 Det_ReportError_CallCount = 0;
Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId)
{
    Det_ReportError_CallCount++;
    (void)ModuleId;
    (void)InstanceId;
    (void)ApiId;
    (void)ErrorId;
    return E_OK;
}

/* Test Fixtures */
static int setup(void **state) {
    (void)state;
    Det_ReportError_CallCount = 0;
    return 0;
}

static int teardown(void **state) {
    (void)state;
    J1939Nm_DeInit();
    return 0;
}

/* Test: Init with valid config */
/** @req SWS_J1939Nm_00001 */
static void test_J1939Nm_Init_Valid(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    J1939Nm_StateType state;
    Std_ReturnType result = J1939Nm_GetState(TEST_CHANNEL, &state);
    
    assert_int_equal(result, E_OK);
    assert_int_equal(state, J1939NM_STATE_WAIT_FOR_AC);
}

/* Test: Init with NULL config */
/** @req SWS_J1939Nm_00001 */
static void test_J1939Nm_Init_NullConfig(void **state) {
    (void)state;
    
    J1939Nm_Init(NULL_PTR);
    
    assert_int_equal(Det_ReportError_CallCount, 1);
}

/* Test: GetVersionInfo */
#if (J1939NM_VERSION_INFO_API == STD_ON)
/** @req SWS_J1939Nm_00003 */
static void test_J1939Nm_GetVersionInfo_Valid(void **state) {
    (void)state;
    
    Std_VersionInfoType versionInfo;
    J1939Nm_GetVersionInfo(&versionInfo);
    
    assert_int_equal(versionInfo.vendorID, J1939NM_VENDOR_ID);
    assert_int_equal(versionInfo.moduleID, J1939NM_MODULE_ID);
    assert_int_equal(versionInfo.sw_major_version, J1939NM_SW_MAJOR_VERSION);
    assert_int_equal(versionInfo.sw_minor_version, J1939NM_SW_MINOR_VERSION);
}

/** @req SWS_J1939Nm_00003 */
static void test_J1939Nm_GetVersionInfo_NullPointer(void **state) {
    (void)state;
    
    J1939Nm_GetVersionInfo(NULL_PTR);
    
    assert_int_equal(Det_ReportError_CallCount, 1);
}
#endif

/* Test: GetState before Init */
/** @req SWS_J1939Nm_00001 */
static void test_J1939Nm_GetState_NotInitialized(void **state) {
    (void)state;
    
    J1939Nm_StateType state;
    Std_ReturnType result = J1939Nm_GetState(TEST_CHANNEL, &state);
    
    assert_int_equal(result, E_NOT_OK);
}

/* Test: Set/Get Address */
/** @req SWS_J1939Nm_00008 */
static void test_J1939Nm_SetGetAddress_Valid(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    J1939Nm_AddressType address = 0x85;
    Std_ReturnType result = J1939Nm_SetAddress(TEST_CHANNEL, address);
    assert_int_equal(result, E_OK);
    
    J1939Nm_AddressType readAddress;
    result = J1939Nm_GetAddress(TEST_CHANNEL, &readAddress);
    assert_int_equal(result, E_OK);
    assert_int_equal(readAddress, address);
}

/* Test: Set/Get Name */
/** @req SWS_J1939Nm_00010 */
static void test_J1939Nm_SetGetName_Valid(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    J1939Nm_NameType name = 0x00017D1000000001ULL;
    Std_ReturnType result = J1939Nm_SetName(TEST_CHANNEL, name);
    assert_int_equal(result, E_OK);
    
    J1939Nm_NameType readName;
    result = J1939Nm_GetName(TEST_CHANNEL, &readName);
    assert_int_equal(result, E_OK);
    assert_int_equal(readName, name);
}

/* Test: BusOff handling */
static void test_J1939Nm_BusOffHandling(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    /* Set BusOff state */
    Std_ReturnType result = J1939Nm_SetBusOffState(TEST_CHANNEL, TRUE);
    assert_int_equal(result, E_OK);
    
    /* Check BusOff state */
    boolean busOffState;
    result = J1939Nm_GetBusOffState(TEST_CHANNEL, &busOffState);
    assert_int_equal(result, E_OK);
    assert_true(busOffState);
    
    /* Check state is BUS_OFF */
    J1939Nm_StateType state;
    result = J1939Nm_GetState(TEST_CHANNEL, &state);
    assert_int_equal(result, E_OK);
    assert_int_equal(state, J1939NM_STATE_BUS_OFF);
}

/* Test: MainFunction */
/** @req SWS_J1939Nm_00004 */
static void test_J1939Nm_MainFunction(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    /* Call MainFunction multiple times */
    for (int i = 0; i < 100; i++) {
        J1939Nm_MainFunction();
    }
    
    /* Verify state transition or other behavior */
    J1939Nm_StateType state;
    Std_ReturnType result = J1939Nm_GetState(TEST_CHANNEL, &state);
    assert_int_equal(result, E_OK);
}

/* Test: RxIndication for Address Claimed */
/** @req SWS_J1939Nm_00013 */
static void test_J1939Nm_RxIndication_AddressClaimed(void **state) {
    (void)state;
    
    J1939Nm_ChannelConfigType channelConfig = {
        .ChannelId = TEST_CHANNEL,
        .NodeId = 0,
        .Name = TEST_NAME,
        .Address = TEST_ADDRESS,
        .PreferredAddress = TEST_ADDRESS,
        .ArbitraryAddressCapable = TRUE,
        .AcDelayMin = 50,
        .AcDelayMax = 150,
        .AcTimeout = 250,
        .BusOffRecoveryTime = 1000
    };
    
    J1939Nm_ConfigType config = {
        .ChannelConfig = &channelConfig,
        .NumChannels = 1,
        .DevErrorDetect = TRUE,
        .VersionInfoApi = TRUE,
        .NodeDetectionEnabled = TRUE,
        .NodeMonitoringEnabled = TRUE
    };
    
    J1939Nm_Init(&config);
    
    uint8 data[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
    uint32 canId = J1939NM_PDU_ADDRESS_CLAIMED | TEST_ADDRESS;
    
    J1939Nm_RxIndication(TEST_CHANNEL, canId, data, 8);
    
    /* Verify no crash - actual behavior depends on NAME comparison */
}

/* NAME 位域布局：每个字段的 mask 必须与 shift/width 自洽，且位段互不重叠（J1939-81） */
static void test_J1939Nm_NameBitfieldLayout(void **state) {
    (void)state;
    struct {
        uint64 mask;
        uint8 shift;
        uint8 width;
    } fields[] = {
        { J1939NM_NAME_IDENTITY_NUMBER_MASK, J1939NM_NAME_IDENTITY_NUMBER_SHIFT, 21U },
        { J1939NM_NAME_MANUFACTURER_CODE_MASK, J1939NM_NAME_MANUFACTURER_CODE_SHIFT, 11U },
        { J1939NM_NAME_ECU_INSTANCE_MASK, J1939NM_NAME_ECU_INSTANCE_SHIFT, 3U },
        { J1939NM_NAME_FUNCTION_INSTANCE_MASK, J1939NM_NAME_FUNCTION_INSTANCE_SHIFT, 5U },
        { J1939NM_NAME_FUNCTION_MASK, J1939NM_NAME_FUNCTION_SHIFT, 8U },
        { J1939NM_NAME_RESERVED_MASK, J1939NM_NAME_RESERVED_SHIFT, 1U },
        { J1939NM_NAME_VEHICLE_SYSTEM_MASK, J1939NM_NAME_VEHICLE_SYSTEM_SHIFT, 4U },
        { J1939NM_NAME_VEHICLE_SYSTEM_INSTANCE_MASK, J1939NM_NAME_VEHICLE_SYSTEM_INSTANCE_SHIFT, 4U },
        { J1939NM_NAME_INDUSTRY_GROUP_MASK, J1939NM_NAME_INDUSTRY_GROUP_SHIFT, 3U },
        { J1939NM_NAME_ARBITRARY_ADDRESS_CAPABLE_MASK, J1939NM_NAME_ARBITRARY_ADDRESS_CAPABLE_SHIFT, 1U },
    };
    uint64 occupied = 0ULL;
    size_t index;

    for (index = 0U; index < (sizeof(fields) / sizeof(fields[0])); index++) {
        uint64 expected = ((1ULL << fields[index].width) - 1ULL) << fields[index].shift;
        assert_int_equal((LargestIntegralType)fields[index].mask, (LargestIntegralType)expected);
        assert_int_equal((LargestIntegralType)(occupied & fields[index].mask), 0);
        occupied |= fields[index].mask;
    }

    /* 10 个字段应连续覆盖 bit 0..60，bit 61..63 保留 */
    assert_int_equal((LargestIntegralType)occupied, (LargestIntegralType)((1ULL << 61) - 1ULL));
    assert_int_equal((LargestIntegralType)((J1939NM_DEFAULT_IDENTITY_NUMBER << J1939NM_NAME_IDENTITY_NUMBER_SHIFT) &
                                            ~J1939NM_NAME_IDENTITY_NUMBER_MASK), 0);
    assert_int_equal((LargestIntegralType)((J1939NM_DEFAULT_MANUFACTURER_CODE << J1939NM_NAME_MANUFACTURER_CODE_SHIFT) &
                                            ~J1939NM_NAME_MANUFACTURER_CODE_MASK), 0);
}

/* Test Suite */
int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test_setup_teardown(test_J1939Nm_Init_Valid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_Init_NullConfig, setup, teardown),
#if (J1939NM_VERSION_INFO_API == STD_ON)
        cmocka_unit_test_setup_teardown(test_J1939Nm_GetVersionInfo_Valid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_GetVersionInfo_NullPointer, setup, teardown),
#endif
        cmocka_unit_test_setup_teardown(test_J1939Nm_GetState_NotInitialized, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_SetGetAddress_Valid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_SetGetName_Valid, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_BusOffHandling, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_MainFunction, setup, teardown),
        cmocka_unit_test_setup_teardown(test_J1939Nm_RxIndication_AddressClaimed, setup, teardown),
        cmocka_unit_test(test_J1939Nm_NameBitfieldLayout),
    };
    
    return cmocka_run_group_tests(tests, NULL, NULL);
}
