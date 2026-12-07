#pragma once

//어떠한 데이터를 보낼것인지.
namespace ENUM
{
	enum CMDCODE
	{
		Connect = 0, //채널에 입장하자 ClientId 부여받음
		ClientInfoData, // 클라이언트 위치,색깔,크기 정보
		BlockData, //블록에 대한 정보
		StartGame, //클라이언트에서 Matching 준비완료가 됬다는 신호 / 서버에서 3명이 되서 Matching 이 준비가 완료됬다는 신호
		MatchingCancle, // 클라이언트에서 Matching 을 취소하겠다는 신호를 서버에게 보냄.
		//필요한것을 추가할예정
		BlockDataRecv, // 서버가 생성한 다음 웨이브 벽 정보 (서버 -> 게임 중인 클라이언트)
		CollisionResult, // 서버가 판정한 충돌 결과 + 공유 HP (서버 -> 게임 중인 클라이언트)
		DisconnectClient, // 인게임 중 클라이언트가 게임을 종료하였을 때 서버로 종료했다는 걸 보내줌
		DisConnectClientInfo, // 종료한 클라이언트 ID -> 클라가 종료했을 때 나머지 클라에게 정보를 보내기 위함
		GAMEOVER // 클라이언트가 게임오버/승리 화면에서 메인으로 돌아감
	};
}

// 플레이어 위치 정보 패킷
struct ClientInfoPacket
{
	float pos_x;

	float color_r;
	float color_g;
	float color_b;

	float scale_x;
	float scale_y;
};

// 블록을 생성할 때 사용하는 랜덤 시드값
struct BlockCreateInfo
{
	int	random_num[36][3];
	int cur_idx = 0;
	float color[3][3][3];
};

// 서버 충돌 판정 결과
struct CollisionResultInfo
{
	int cur_idx = 0;	// 판정한 웨이브 번호
	int hit_mask = 0;	// 맞은 플레이어 (1 << ClientID)
	int hp = 0;			// 공유 HP (충돌 누적 횟수)
};


struct MYCMD
{
	int Code = 0;			//명령코드
	int Size = 0;			//질실적인 내용부의 데이터 크기
	int ClientID = 0;
};





