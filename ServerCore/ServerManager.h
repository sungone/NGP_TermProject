#pragma once

#include "GameRules.h"

/****************************************************************************
*    ServerManager   : Client 들을 관리하기위한 클래스이다
*    - 접속한 소켓별 세션(ClientID, 매칭 준비 여부, 게임 참여 여부, 플레이어 상태) 관리
*    - 웨이브(벽) 생성과 충돌 판정은 서버가 담당하고 결과만 클라이언트에게 보냄
*****************************************************************************/

// 서버가 충돌 판정에 쓰는 플레이어 상태 (ClientInfoData 패킷으로 갱신)
struct PlayerState
{
	float posX = 0.f;
	float color[3] = { 1.f, 0.f, 0.f };
	bool isSmall = false;
};

struct Session
{
	SOCKET socket = INVALID_SOCKET;
	int clientId = 0;		// 0 이면 아직 ID 없음
	bool ready = false;		// 매칭 대기 중
	bool inGame = false;	// 현재 판에 참여 중
	PlayerState state;
};

class ServerManager
{
public:
	ServerManager();
	~ServerManager();

	void	PrintClinetInfo(SOCKET socket, string Message);
	void	PushClient(SOCKET socket);
	int		GetClinetCount();
public:
	//실질적인 함수구현부
	void PacketDecode(SOCKET socket); //Packet의 정보를 확인하여 실질적인 함수부를 실행해줌. 연결이 끊기면 세션 정리
	void RecvConnect(SOCKET socket); //요청을 받아 ID 부여해줌
	void RecvSendStartGame(SOCKET socket); // Matching 요청 받아서 처리해줌.
	void RecvMathcingCancle(SOCKET socket); //MachingCancle 요청 받아서 처리해줌
	void PlayerInfo(SOCKET socket, MYCMD& cmd); //플레이어의 정보를 저장하고 다른 클라이언트에게 브로드캐스팅
	void GameOver(SOCKET socket); // 클라이언트가 게임오버/승리 화면에서 나감

private:
	void RemoveClient(SOCKET socket); // 정상/비정상 종료 공통 정리 (ID 반납, 퇴장 알림, 소켓 닫기)
	Session* FindSession(SOCKET socket); // _mutex 잡은 상태에서 호출

	// 웨이브(벽) 생성 + 충돌 판정
	void StartGame(); // _mutex 잡은 상태에서 호출
	void WaveLoop(int gameId); // 게임 1판 동안 일정 간격으로 웨이브 전송 + 판정
	void BroadcastWave(); // _mutex 잡은 상태에서 호출
	void JudgeCollision(); // _mutex 잡은 상태에서 호출
	void GenerateRandomNum();
	void SendToInGame(const void* cmd, int cmdSize, const void* body, int bodySize); // _mutex 잡은 상태에서 호출

private:
	mutex _mutex;
	map<SOCKET, Session> _sessions;

	int _hp = 0;
	bool _playing = false; // 웨이브 진행 중
	int _gameId = 0; // 게임이 새로 시작될 때 증가 -> 이전 판의 WaveLoop 종료
	int _curIdx = 0; // 현재 웨이브 번호
	int _randomNum[GameRules::RANDOM_ROWS][GameRules::RANDOM_COLS] = {};
};
