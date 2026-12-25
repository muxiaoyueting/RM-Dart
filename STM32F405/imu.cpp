#include "imu.h"
#include "label.h"
void IMU::Init(UART* huart, USART_TypeDef* Instance, const uint32_t BaudRate, IMU_TYPE type)
{
	huart->Init(Instance, BaudRate).DMARxInit();
	m_uart = huart;
	this->type = type;
	queueHandler = &huart->UartQueueHandler;
}

void IMU::Decode()
{
    uint16_t received = 0;
    if (!m_uart || !m_uart->Receive(rxData, received)) return;
    if (type == IMU601)
    {
        DecodeFrame(rxData, received);
        return;
    }
    // Preserve partial CH010/HI226 frames across UART IDLE/DMA boundaries.
    if (received > sizeof(stream) - stream_size) stream_size = 0;
    memcpy(stream + stream_size, rxData, received);
    stream_size += received;
    while (stream_size >= 2)
    {
        if (stream[0] != 0x5A || stream[1] != 0xA5)
        {
            memmove(stream, stream + 1, --stream_size);
            continue;
        }
        if (stream_size < 6) break;
        const uint16_t payload = uint16_t(stream[2]) | (uint16_t(stream[3]) << 8);
        if (!payload || payload > UART_MAX_LEN - 6)
        {
            memmove(stream, stream + 1, --stream_size);
            continue;
        }
        const uint16_t total = payload + 6;
        if (stream_size < total) break;
        const uint16_t expected = uint16_t(stream[4]) | (uint16_t(stream[5]) << 8);
        crc = 0;
        (void)Check(stream, 4, 0);
        const bool valid = Check(stream + 6, payload, expected);
        crc = 0;
        if (valid)
        {
            DecodeFrame(stream, total);
            stream_size -= total;
            memmove(stream, stream + total, stream_size);
        }
        else memmove(stream, stream + 1, --stream_size);
    }
}
void IMU::DecodeFrame(uint8_t* frame, uint16_t size)
{
    if (type == IMU601)
    {
        if (size < 5 || frame[0] != 0x55 || frame[1] != 0x55) return;
        const unsigned body_size = frame[3];
        if (body_size + 5 > size || !Check(frame, body_size + 4, frame[body_size + 4])) return;
        uint8_t* data = frame + 4;
        if (frame[2] == 0x01 && body_size >= 6)
        {
            angle.roll = getword(data[1], data[0]) * 180.f / 32768.f;
            angle.pitch = getword(data[3], data[2]) * 180.f / 32768.f;
            angle.yaw = getword(data[5], data[4]) * 180.f / 32768.f;
        }
        else if (frame[2] == 0x03 && body_size >= 12)
        {
            acceleration.x = getword(data[1], data[0]) * ACC_FSR / 32768.f;
            acceleration.y = getword(data[3], data[2]) * ACC_FSR / 32768.f;
            acceleration.z = getword(data[5], data[4]) * ACC_FSR / 32768.f;
            angularvelocity.roll = getword(data[7], data[6]) * GYRO_FSR / 32768.f;
            angularvelocity.pitch = getword(data[9], data[8]) * GYRO_FSR / 32768.f;
            angularvelocity.yaw = getword(data[11], data[10]) * GYRO_FSR / 32768.f;
        }
    }
    else if ((type == CH010 || type == HI226) && size >= 66 && frame[6] == 0x91)
    {
        // Same 0x91 field offsets/units as the original implementation.
        const int offset = 6;
        acceleration.x = R4(frame + offset + 12);
        acceleration.y = R4(frame + offset + 16);
        acceleration.z = R4(frame + offset + 20);
        angularvelocity.pitch = R4(frame + offset + 24);
        angularvelocity.roll = R4(frame + offset + 28);
        angularvelocity.yaw = R4(frame + offset + 32);
        angle.pitch = R4(frame + offset + 48);
        angle.roll = R4(frame + offset + 52);
        angle.yaw = R4(frame + offset + 56);
    }
}

float IMU::GetAngleYaw()
{
	return angle.yaw;
}

float IMU::getangularvelocitypitch()
{
	return angularvelocity.pitch;
}

float IMU::GetAnglePitch()
{
	return angle.pitch;
}

float IMU::GetAngleRoll()
{
	return angle.roll;
}

float* IMU::GetAcceleration()
{
    acceleration_copy[0] = acceleration.x;
    acceleration_copy[1] = acceleration.y;
    acceleration_copy[2] = acceleration.z;
    return acceleration_copy;
}

bool IMU::Check(uint8_t* pdata, uint8_t len, uint32_t com)
{
	if (type == IMU601)
	{
		uint8_t t = 0;
		for (int i = 0; i < len; i++)
		{
			t += pdata[i];
		}
		return t == com;
	}
	else if (type == CH010 || type == HI226)
	{
		for (int j = 0; j < len; ++j)
		{
			uint32_t i;
			uint32_t byte = pdata[j];
			crc ^= byte << 8;
			for (i = 0; i < 8; ++i)
			{
				uint32_t temp = crc << 1;
				if (crc & 0x8000)
				{
					temp ^= 0x1021;
				}
				crc = temp;
			}
		}
		return crc == com;
	}
    return false;
}


int16_t IMU::getword(uint8_t HighBit, uint8_t LowBits)
{
	return HighBit << 8 | LowBits;
}