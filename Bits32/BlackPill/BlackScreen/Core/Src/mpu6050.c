
#include <math.h>
#include "main.h"
#include "mpu6050.h"

const long Accel_Z_corrector = 14418.0;
static uint8_t (*I2C_Recive)(uint16_t DevAddress,uint16_t reg,uint8_t *pData, uint16_t Size);
static uint8_t (*I2C_Transmit)(uint16_t DevAddress,uint16_t reg,uint8_t *pData, uint16_t Size);
static uint8_t (*I2C_Recive_Blocking)(uint16_t DevAddress, uint16_t MemAddress, uint16_t MemAddSize, uint8_t *pData, uint16_t Size);
static uint8_t (*I2C_Transmit_Blocking)(uint16_t Dev_Address, uint8_t Mem_Adress, uint8_t Mem_AddSize, uint8_t *p_Data, uint16_t _Size, uint32_t _Timeout);

uint8_t mpu_debug_error = 0;
uint8_t mpu_read_id = 0;

uint8_t MPU6050_Init(MPU6050_t *MpuData){

    uint8_t check = 0;
    uint8_t Data;
    uint8_t status;

    MpuData->DMAREADY = 1;
    mpu_debug_error = 0;
    mpu_read_id = 0;

    // 1. Leer WHO_AM_I bloqueante
    status = I2C_Recive_Blocking(MPU6050_ADDR, WHO_AM_I_REG, 1, &check, 1);
    mpu_read_id = check;
    if (check != 0x68) {
        if (status != 0) {
            mpu_debug_error = 0x01; // Error físico de comunicación I2C (NACK / Bus ocupado)
            return 1;
        } else {
            mpu_debug_error = 0x02; // ID incorrecto (el sensor respondió, pero no es un MPU6050)
            return 2;
        }
    }

    // 2. Despertar el sensor (PWR_MGMT_1)
    Data = 0x00;
    status = I2C_Transmit_Blocking(MPU6050_ADDR, PWR_MGMT_1_REG, 1, &Data, 1, 1000);
    if (status != 0) {
        mpu_debug_error = 0x03; // Error escribiendo PWR_MGMT_1
        return 3;
    }

    // 3. Configurar DATA RATE a 1KHz (SMPLRT_DIV)
    Data = 0x07;
    status = I2C_Transmit_Blocking(MPU6050_ADDR, SMPLRT_DIV_REG, 1, &Data, 1, 1000);
    if (status != 0) {
        mpu_debug_error = 0x04; // Error escribiendo SMPLRT_DIV
        return 4;
    }

    // 4. Configurar acelerómetro (ACCEL_CONFIG) -> ±2g
    Data = 0x00;
    status = I2C_Transmit_Blocking(MPU6050_ADDR, ACCEL_CONFIG_REG, 1, &Data, 1, 1000);
    if (status != 0) {
        mpu_debug_error = 0x05; // Error escribiendo ACCEL_CONFIG
        return 5;
    }

    // 5. Configurar giroscopio (GYRO_CONFIG) -> ±250 °/s
    Data = 0x00;
    status = I2C_Transmit_Blocking(MPU6050_ADDR, GYRO_CONFIG_REG, 1, &Data, 1, 1000);
    if (status != 0) {
        mpu_debug_error = 0x06; // Error escribiendo GYRO_CONFIG
        return 6;
    }

    // 6. Configurar filtro pasabajos (LOWPASS_CONFIG)
    Data = 0x03;
    status = I2C_Transmit_Blocking(MPU6050_ADDR, LOWPASS_CONFIG, 1, &Data, 1, 1000);
    if (status != 0) {
        mpu_debug_error = 0x07; // Error escribiendo LOWPASS_CONFIG
        return 7;
    }

    return 0; // Inicialización exitosa!
}

void MPU6050_Read_All(MPU6050_t *MpuData) {

    // Read 14 BYTES of data starting from ACCEL_XOUT_H register

//    if(!MpuData->DMAREADY)
//    	return;

    I2C_Recive(MPU6050_ADDR, ACCEL_XOUT_H_REG,MpuData->Rec_Data, 14);
//    MpuData->DMAREADY=0;

}

void MPU6050_Calibrate(MPU6050_t *mpu){
	int32_t temp_raw[6] = {0};

	for (uint16_t i=0; i < NUM_SAMPLES; i++){
		I2C_Recive_Blocking(MPU6050_ADDR, ACCEL_XOUT_H_REG, 1, mpu->Rec_Data, 14);
		temp_raw[0] += (int16_t)((mpu->Rec_Data[0] << 8) | mpu->Rec_Data[1]);
		temp_raw[1] += (int16_t)((mpu->Rec_Data[2] << 8) | mpu->Rec_Data[3]);
		temp_raw[2] += (int16_t)((mpu->Rec_Data[4] << 8) | mpu->Rec_Data[5]);

		temp_raw[3] += (int16_t)((mpu->Rec_Data[8 ] << 8) | mpu->Rec_Data[9 ]);
		temp_raw[4] += (int16_t)((mpu->Rec_Data[10] << 8) | mpu->Rec_Data[11]);
		temp_raw[5] += (int16_t)((mpu->Rec_Data[12] << 8) | mpu->Rec_Data[13]);
		HAL_Delay(1); // Pequeña pausa para no saturar el bus I2C y dejar actualizar al sensor
	}

    mpu->Accel.X_Offset = (int16_t)(temp_raw[0] >> NUM_SAMPLES_BITS);
    mpu->Accel.Y_Offset = (int16_t)(temp_raw[1] >> NUM_SAMPLES_BITS);
    mpu->Accel.Z_Offset = (int16_t)(temp_raw[2] >> NUM_SAMPLES_BITS)/* - SCALE_FACTOR*/;

    mpu->Gyro.X_Offset = (int16_t)(temp_raw[3] >> NUM_SAMPLES_BITS);
	mpu->Gyro.Y_Offset = (int16_t)(temp_raw[4] >> NUM_SAMPLES_BITS);
	mpu->Gyro.Z_Offset = (int16_t)(temp_raw[5] >> NUM_SAMPLES_BITS);

	//mpu->Angle.pitch = atan2f(mpu->Acc.offset.y, sqrtf(mpu->Acc.offset.x * mpu->Acc.offset.x + mpu->Acc.offset.z * mpu->Acc.offset.z)) * 180.0f / M_PI;
	//mpu->Angle.roll  = atan2f(-mpu->Acc.offset.x, mpu->Acc.offset.z) * 180.0f / M_PI;
}

void MPU6050_MAF(MPU6050_t *mpu){ //Moving Average Filter
	if(mpu->MAF.isOn){
		mpu->MAF.isOn = 0;
		for(uint8_t channel = 0; channel < NUM_AXIS; channel++){
			mpu->MAF.sumData[channel] -= mpu->MAF.mediaBuffer[mpu->MAF.index][channel];
			mpu->MAF.sumData[channel] += mpu->MAF.rawData[channel];
			mpu->MAF.mediaBuffer[mpu->MAF.index][channel] = mpu->MAF.rawData[channel];
			mpu->MAF.filtredData[channel] = (mpu->MAF.sumData[channel] >> NUM_MAF_BITS);
		}
		mpu->MAF.index++;
		mpu->MAF.index &= (NUM_MAF - 1);

		// ACC: CALCULATE TRUE ACCELERATION

		mpu->MAF.filtredData[0] = mpu->MAF.filtredData[0] - mpu->Accel.X_Offset;
		mpu->MAF.filtredData[1] = mpu->MAF.filtredData[1] - mpu->Accel.Y_Offset;
		mpu->MAF.filtredData[2]  = mpu->MAF.filtredData[2] - mpu->Accel.Z_Offset;
		// GYR: CALCULATE TRUE ACCELERATION
		mpu->MAF.filtredData[3] = mpu->MAF.filtredData[3] - mpu->Gyro.X_Offset;
		mpu->MAF.filtredData[4] = mpu->MAF.filtredData[4] - mpu->Gyro.Y_Offset;
		mpu->MAF.filtredData[5] = mpu->MAF.filtredData[5] - mpu->Gyro.Z_Offset;

		mpu->Accel.X_filtered = mpu->MAF.filtredData[0] - mpu->Accel.X_Offset;
		mpu->Accel.Y_filtered = mpu->MAF.filtredData[1] - mpu->Accel.Y_Offset;
		mpu->Accel.Z_filtered  = mpu->MAF.filtredData[2] - mpu->Accel.Z_Offset;
		// GYR: CALCULATE TRUE ACCELERATION
		mpu->Gyro.X_filtered = mpu->MAF.filtredData[3] - mpu->Gyro.X_Offset;
		mpu->Gyro.Y_filtered = mpu->MAF.filtredData[4] - mpu->Gyro.Y_Offset;
		mpu->Gyro.Z_filtered = mpu->MAF.filtredData[5] - mpu->Gyro.Z_Offset;
	}
}

void MPU6050_NonBlocking_DMA(uint8_t (*Master_Transmit)(uint16_t DevAddress,uint16_t reg,uint8_t *pData, uint16_t Size),uint8_t (*Master_Recive)(uint16_t DevAddress,uint16_t reg,uint8_t *pData, uint16_t Size)){
	I2C_Transmit = Master_Transmit;
	I2C_Recive = Master_Recive;
}

void MPU6050_I2C_Blocking(uint8_t (*Recive_Blocking)(uint16_t DevAddress, uint16_t MemAddress, uint16_t MemAddSize, uint8_t *pData, uint16_t Size),uint8_t (*Transmit_Blocking)(uint16_t Dev_Address, uint8_t Mem_Adress, uint8_t Mem_AddSize, uint8_t *p_Data, uint16_t _Size, uint32_t _Timeout)){
	I2C_Recive_Blocking = Recive_Blocking;
	I2C_Transmit_Blocking = Transmit_Blocking;
}
