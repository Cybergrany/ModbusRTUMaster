#ifndef ModbusRTUMaster_h
#define ModbusRTUMaster_h

#include "Arduino.h"
#include "ModbusADU.h"
#include "ModbusRTUComm.h"
#include "ModbusRTUMasterLock.h"

// Standard unit-zero broadcasts and FC 0x45 targeted broadcasts return without
// reading a response. Compatibility therefore depends on Comm preserving its
// post-transmit quiet period and blocking the next TX until that gate expires.
// An older Comm can share the same writeAdu() signature while silently lacking
// that ordering contract, so reject the mismatched tuple at compile time.
#if !defined(MBUS_RTU_COMM_HAS_NO_RESPONSE_GATE) || \
    MBUS_RTU_COMM_HAS_NO_RESPONSE_GATE != 1
#error "ModbusRTUMaster requires MBUS_RTU_COMM_HAS_NO_RESPONSE_GATE=1 from the pinned ModbusRTUComm"
#endif

// Targeted broadcast (FC 0x45)
// ----------------------------
// The master can address a specific slave using Modbus function 0x45 while
// keeping unitId at 0. Data[0] contains the target slave id and data[1]
// carries the inner function code (0x05, 0x06, 0x0F or 0x10). The remaining
// bytes hold the inner PDU exactly as a normal unicast write. No response is
// expected; ModbusRTUComm owns the post-transmit silence and next-message gate.
static const uint8_t FC_TARGETED_BROADCAST = 0x45;
static const uint16_t FC69_MAX_REGS = 122;
static const uint16_t FC69_MAX_COILS = 1952;

enum ModbusRTUMasterError : uint8_t {
  MODBUS_RTU_MASTER_SUCCESS = 0,
  MODBUS_RTU_MASTER_INVALID_ID = 1,
  MODBUS_RTU_MASTER_INVALID_BUFFER = 2,
  MODBUS_RTU_MASTER_INVALID_QUANTITY = 3,
  MODBUS_RTU_MASTER_RESPONSE_TIMEOUT = 4,
  MODBUS_RTU_MASTER_FRAME_ERROR = 5,
  MODBUS_RTU_MASTER_CRC_ERROR = 6,
  MODBUS_RTU_MASTER_UNKNOWN_COMM_ERROR = 7,
  MODBUS_RTU_MASTER_UNEXPECTED_ID = 8,
  MODBUS_RTU_MASTER_EXCEPTION_RESPONSE = 9,
  MODBUS_RTU_MASTER_UNEXPECTED_FUNCTION_CODE = 10,
  MODBUS_RTU_MASTER_UNEXPECTED_LENGTH = 11,
  MODBUS_RTU_MASTER_UNEXPECTED_BYTE_COUNT = 12,
  MODBUS_RTU_MASTER_UNEXPECTED_ADDRESS = 13,
  MODBUS_RTU_MASTER_UNEXPECTED_VALUE = 14,
  MODBUS_RTU_MASTER_UNEXPECTED_QUANTITY = 15,
  MODBUS_RTU_MASTER_INVALID_TARGET_ID = 16,
  MODBUS_RTU_MASTER_FC69_INVALID_INNER_FC = 17,
  MODBUS_RTU_MASTER_FC69_INVALID_QUANTITY = 18,
  MODBUS_RTU_MASTER_FC69_LENGTH_OVERFLOW = 19
};

// Lightweight error string helper for logs (const data only).
const char* modbusRtuMasterErrorToString(ModbusRTUMasterError err);

class ModbusRTUMaster {
  public:
    ModbusRTUMaster(Stream& serial, int8_t dePin = -1, int8_t rePin = -1);
    void setTimeout(unsigned long timeout);
    void begin(unsigned long baud, uint32_t config = SERIAL_8N1);

// These methods are exposed only when the pinned Comm dependency advertises
// the capability. This keeps intermediate replay commits buildable against the
// immutable provenance seed; the final compatibility tuple enables them.
#if defined(MBUS_RTU_COMM_HAS_ONE_SHOT_GAPS) && MBUS_RTU_COMM_HAS_ONE_SHOT_GAPS
    void setPreTxGapUsOnce(uint32_t extraGapUs);
    void setPostTxGapUsOnce(uint32_t extraGapUs);
#endif
#if defined(MBUS_CONGESTION_DIAG) && MBUS_CONGESTION_DIAG && \
    defined(MBUS_RTU_COMM_HAS_TX_GATE_SNAPSHOT) && MBUS_RTU_COMM_HAS_TX_GATE_SNAPSHOT
    uint32_t remainingTxGateUs(uint32_t nowUs) const {
      return _rtuComm.remainingTxGateUs(nowUs);
    }
#endif
#if defined(MBUS_DETAILED_METRICS) && MBUS_DETAILED_METRICS && \
    defined(MBUS_RTU_COMM_HAS_DEBUG_INFO) && MBUS_RTU_COMM_HAS_DEBUG_INFO
    const ModbusRTUComm::DebugInfo& debugInfo() const {
      return _rtuComm.debugInfo();
    }
#endif
#if defined(MBUS_RTU_RX_DIAG) && MBUS_RTU_RX_DIAG
    ModbusRTUComm::RxDiagnostics takeRxDiagnostics() {
      return _rtuComm.takeRxDiagnostics();
    }
#endif
#if defined(MBUS_RTU_COMM_HAS_RX_STACK_SNAPSHOT) && \
    MBUS_RTU_COMM_HAS_RX_STACK_SNAPSHOT
    ModbusRTUComm::RxThreadStackSnapshot rxThreadStackSnapshot() const {
      return _rtuComm.rxThreadStackSnapshot();
    }
#endif

    ModbusRTUMasterError readCoils(uint8_t id, uint16_t startAddress,
                                  bool buf[], uint16_t quantity,
                                  MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError readDiscreteInputs(
        uint8_t id, uint16_t startAddress, bool buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError readHoldingRegisters(
        uint8_t id, uint16_t startAddress, uint16_t buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError readInputRegisters(
        uint8_t id, uint16_t startAddress, uint16_t buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);

    ModbusRTUMasterError writeSingleCoil(uint8_t id, uint16_t address,
                                         bool value);
    ModbusRTUMasterError writeSingleHoldingRegister(uint8_t id,
                                                    uint16_t address,
                                                    uint16_t value);
    ModbusRTUMasterError writeMultipleCoils(
        uint8_t id, uint16_t startAddress, bool buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError writeMultipleHoldingRegisters(
        uint8_t id, uint16_t startAddress, uint16_t buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);

    // FC69 targeted broadcast helpers. They are fire-and-forget: a successful
    // call means the frame was admitted to the Comm transmit path, not that a
    // slave acknowledged or applied the write.
    ModbusRTUMasterError fc69WriteSingleCoil(uint8_t targetId,
                                             uint16_t address, bool value);
    ModbusRTUMasterError fc69WriteSingleHoldingRegister(uint8_t targetId,
                                                        uint16_t address,
                                                        uint16_t value);
    ModbusRTUMasterError fc69WriteMultipleCoils(
        uint8_t targetId, uint16_t startAddress, const bool buf[],
        uint16_t quantity, MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError fc69WriteMultipleHoldingRegisters(
        uint8_t targetId, uint16_t startAddress, const uint16_t buf[],
        uint16_t quantity, MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError fc69WriteRaw(
        uint8_t targetId, uint8_t innerFc, const uint8_t* innerPdu,
        uint8_t innerLen, MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);

    // Reserved FC69 target zero carries an application record set. Keep the
    // normal targeted APIs strict so no bad unit ID can turn into a group.
    // The address is a format discriminator, never a slave register index.
    ModbusRTUMasterError fc69WriteGroup(const uint8_t* payload, uint16_t bytes) {
      if (!payload) return MODBUS_RTU_MASTER_INVALID_BUFFER;
      if (!bytes || bytes > 2 * FC69_MAX_REGS || (bytes & 1U)) {
        return MODBUS_RTU_MASTER_FC69_INVALID_QUANTITY;
      }
      ModbusADU adu;
      adu.setUnitId(0);
      adu.setFunctionCode(FC_TARGETED_BROADCAST);
      adu.data[0] = 0;
      adu.data[1] = 16;
      adu.setDataRegister(2, 0xf100);
      adu.setDataRegister(4, bytes / 2);
      adu.data[6] = static_cast<uint8_t>(bytes);
      for (uint16_t i = 0; i < bytes; ++i) adu.data[7 + i] = payload[i];
      adu.setDataLen(static_cast<uint8_t>(7 + bytes));
      return _rtuComm.writeAdu(adu) ? MODBUS_RTU_MASTER_SUCCESS
                                      : MODBUS_RTU_MASTER_FRAME_ERROR;
    }

    uint8_t getExceptionResponse();

  private:
    ModbusRTUComm _rtuComm;
    uint8_t _exceptionResponse = 0;

    ModbusRTUMasterError _readValues(
        uint8_t id, uint8_t functionCode, uint16_t startAddress, bool buf[],
        uint16_t quantity, MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError _readValues(
        uint8_t id, uint8_t functionCode, uint16_t startAddress,
        uint16_t buf[], uint16_t quantity,
        MBUS_RTU_MASTER_LOCK_TYPE* mut = nullptr);
    ModbusRTUMasterError _writeSingleValue(uint8_t id, uint8_t functionCode,
                                          uint16_t address, uint16_t value);
    ModbusRTUMasterError _translateCommError(ModbusRTUCommError commError);
};

#endif
