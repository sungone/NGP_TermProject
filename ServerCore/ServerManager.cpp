#include "pch.h"
#include "ServerManager.h"
#include "ThreadManager.h"
#include <chrono>
#include <random>

ServerManager::ServerManager()
{
}

ServerManager::~ServerManager()
{

}

void ServerManager::PrintClinetInfo(SOCKET socket, string message)
{

	struct sockaddr_in clientaddr;
	char addr[32];
	int addrlen;
	addrlen = sizeof(clientaddr);

	::getpeername(socket, (struct sockaddr*)&clientaddr, &addrlen);
	inet_ntop(AF_INET, &clientaddr.sin_addr, addr, sizeof(addr));

	cout << "클라이언트 : IP 주소:" << addr << "포트 번호 : " << ntohs(clientaddr.sin_port) << " ";
	cout << message << "\n";

}

void ServerManager::PushClient(SOCKET socket)
{
	lock_guard<mutex> guard(_mutex);
	Session session;
	session.socket = socket;
	_sessions[socket] = session;
}

int ServerManager::GetClinetCount()
{
	lock_guard<mutex> guard(_mutex);
	return static_cast<int>(_sessions.size());
}

Session* ServerManager::FindSession(SOCKET socket)
{
	auto it = _sessions.find(socket);
	if (it == _sessions.end())
		return nullptr;
	return &it->second;
}

void ServerManager::PacketDecode(SOCKET socket)
{
	MYCMD cmd;

	while (::recv(socket, (char*)&cmd, sizeof(MYCMD), MSG_WAITALL) == sizeof(MYCMD))
	{
		bool disconnect = false;

		switch (cmd.Code) // 명령부의 해석에 따라 
		{
		case ENUM::Connect:
			RecvConnect(socket);
			break;
		case ENUM::GAMEOVER:
			GameOver(socket);
			break;
		case ENUM::StartGame:
			RecvSendStartGame(socket);
			break;
		case ENUM::MatchingCancle:
			RecvMathcingCancle(socket);
			break;
		case ENUM::ClientInfoData:
			PlayerInfo(socket , cmd);
			break;
		case ENUM::DisconnectClient:
			disconnect = true;
			break;
		default:
		/*	ErrorHandler("알수없는 명령어 수신했습니다.");*/
			break;
		}

		if (disconnect)
			break;
	}

	// 정상 종료(DisconnectClient) / 강제 종료 / 네트워크 끊김 모두 여기서 정리
	RemoveClient(socket);
}

void ServerManager::RecvConnect(SOCKET socket)
{
	lock_guard<mutex> gard(_mutex);
	PrintClinetInfo(socket, "으로부터 Connection 요청 입력받음");

	Session* session = FindSession(socket);
	if (session == nullptr)
		return;

	//ID부여 : 사용 중이지 않은 가장 작은 ID
	bool used[GameRules::MAX_PLAYER + 1] = {};
	for (auto& [s, other] : _sessions)
		if (other.clientId > 0)
			used[other.clientId] = true;

	for (int id = 1; id <= GameRules::MAX_PLAYER; ++id)
	{
		if (!used[id])
		{
			session->clientId = id;
			break;
		}
	}

	if (session->clientId == 0)
	{
		// 인원 초과 : ID를 주지 않고 연결 종료 -> PacketDecode 가 끝나면서 세션 정리
		PrintClinetInfo(socket, "인원 초과로 연결 거절");
		::shutdown(socket, SD_BOTH);
		return;
	}

	MYCMD cmd;
	cmd.Code = ENUM::Connect;
	cmd.Size = 0;
	cmd.ClientID = session->clientId;

	::send(socket, (char*)&cmd , sizeof(cmd), 0);
}

void ServerManager::RecvSendStartGame(SOCKET socket)
{
	lock_guard<mutex> guard(_mutex);
	PrintClinetInfo(socket, "으로부터 Mathcing 요청 입력받음");

	Session* session = FindSession(socket);
	if (session == nullptr || session->clientId == 0 || session->inGame)
		return;

	session->ready = true;

	int readyCount = 0;
	for (auto& [s, other] : _sessions)
		if (other.ready)
			++readyCount;

	cout << "_readyCount :" << readyCount << "\n";

	if (readyCount == GameRules::MAX_PLAYER)
		StartGame();
}

void ServerManager::RecvMathcingCancle(SOCKET socket)
{
	lock_guard<mutex> guard(_mutex);
	PrintClinetInfo(socket, "으로부터 Mathcing 취소요청 입력받음");

	Session* session = FindSession(socket);
	if (session != nullptr)
		session->ready = false;
}

void ServerManager::StartGame()
{
	MYCMD cmd;
	cmd.Code = ENUM::StartGame;
	cmd.Size = 0;

	// 준비한 플레이어만 이번 판에 참여
	for (auto& [s, session] : _sessions)
	{
		if (!session.ready)
			continue;

		session.ready = false;
		session.inGame = true;
		session.state = PlayerState();
		session.state.posX = GameRules::StartPosX(session.clientId);

		::send(session.socket, (char*)&cmd, sizeof(cmd), 0);
	}

	// 이번 판의 벽은 서버가 생성해서 일정 간격으로 내려보내고, 충돌도 서버가 판정
	_hp = 0;
	_curIdx = 0;
	_playing = true;
	GenerateRandomNum();

	int gameId = ++_gameId;
	ThreadManager::Launch([this, gameId]()
		{
			WaveLoop(gameId);
		});

	cout << "게임 시작 (gameId " << gameId << ")\n";
}

void ServerManager::GenerateRandomNum()
{
	static std::mt19937 gen(std::random_device{}());
	std::uniform_int_distribution<int> dis(0, 99);

	for (int i = 0; i < GameRules::RANDOM_ROWS; ++i)
		for (int j = 0; j < GameRules::RANDOM_COLS; ++j)
			_randomNum[i][j] = dis(gen);
}

void ServerManager::WaveLoop(int gameId)
{
	using namespace GameRules;
	auto startTime = std::chrono::steady_clock::now();

	for (int idx = 1; idx <= LAST_WAVE; ++idx)
	{
		auto waveTime = startTime + WAVE_INTERVAL * idx;

		// 웨이브 전송
		std::this_thread::sleep_until(waveTime);
		{
			lock_guard<mutex> guard(_mutex);
			if (gameId != _gameId || !_playing)
				return;

			_curIdx = idx;
			BroadcastWave();

			if (idx == LAST_WAVE) // 마지막 웨이브는 승리 신호 (판정 없음)
			{
				_playing = false;
				cout << "게임 승리 (gameId " << gameId << ")\n";
				return;
			}
		}

		// 벽이 판정 지점에 오는 시점에 충돌 판정
		std::this_thread::sleep_until(waveTime + JUDGE_DELAY + JUDGE_MARGIN);
		{
			lock_guard<mutex> guard(_mutex);
			if (gameId != _gameId || !_playing)
				return;

			JudgeCollision();
		}
	}
}

void ServerManager::SendToInGame(const void* cmd, int cmdSize, const void* body, int bodySize)
{
	for (auto& [s, session] : _sessions)
	{
		if (!session.inGame)
			continue;

		::send(session.socket, (const char*)cmd, cmdSize, 0);
		if (body != nullptr)
			::send(session.socket, (const char*)body, bodySize, 0);
	}
}

void ServerManager::BroadcastWave()
{
	MYCMD cmd;
	cmd.Code = ENUM::BlockDataRecv;
	cmd.Size = sizeof(BlockCreateInfo);

	BlockCreateInfo blockInfo;
	blockInfo.cur_idx = _curIdx;

	for (int i = 0; i < GameRules::RANDOM_ROWS; ++i)
		for (int j = 0; j < GameRules::RANDOM_COLS; ++j)
			blockInfo.random_num[i][j] = _randomNum[i][j];

	// 기본 색은 빨강, 2스테이지 색은 클라이언트의 Wall::makeWall 이 random_num 으로 정함
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 3; ++j)
		{
			blockInfo.color[i][j][0] = 1.f;
			blockInfo.color[i][j][1] = 0.f;
			blockInfo.color[i][j][2] = 0.f;
		}

	cout << "Wave " << _curIdx << " 벽 정보 전송\n";

	SendToInGame(&cmd, sizeof(cmd), &blockInfo, sizeof(BlockCreateInfo));
}

void ServerManager::JudgeCollision()
{
	using namespace GameRules;

	std::vector<Cell> cells = ComputeBlockedCells(_randomNum, _curIdx);

	int hitMask = 0;
	int hitCount = 0;

	for (auto& [s, session] : _sessions)
	{
		if (!session.inGame)
			continue;

		const PlayerState& st = session.state;
		if (IsHit(cells, _curIdx, st.posX, st.color, st.isSmall))
		{
			hitMask |= (1 << session.clientId);
			++hitCount;
		}
	}

	if (hitCount > 0)
	{
		_hp += DAMAGE_ONCE_PER_WAVE ? 1 : hitCount;
		if (_hp > MAX_HP)
			_hp = MAX_HP;
	}

	cout << "Wave " << _curIdx << " 판정 : 충돌 " << hitCount << "명 (mask " << hitMask << ") hp :" << _hp << "\n";

	MYCMD cmd;
	cmd.Code = ENUM::CollisionResult;
	cmd.Size = sizeof(CollisionResultInfo);

	CollisionResultInfo result;
	result.cur_idx = _curIdx;
	result.hit_mask = hitMask;
	result.hp = _hp;

	SendToInGame(&cmd, sizeof(cmd), &result, sizeof(result));

	if (_hp >= MAX_HP)
	{
		_playing = false;
		cout << "게임 오버 (gameId " << _gameId << ")\n";
	}
}

void ServerManager::PlayerInfo(SOCKET socket, MYCMD& cmd)
{
	ClientInfoPacket packet;

	// 느린 클라이언트가 다른 처리를 막지 않도록 수신은 락 밖에서
	if (::recv(socket, (char*)&packet, sizeof(ClientInfoPacket), MSG_WAITALL) != sizeof(ClientInfoPacket))
		return;

	lock_guard<mutex> guard(_mutex);

	Session* session = FindSession(socket);
	if (session == nullptr || session->clientId == 0)
		return;

	// 충돌 판정용 상태 저장
	session->state.posX = packet.pos_x;
	session->state.color[0] = packet.color_r;
	session->state.color[1] = packet.color_g;
	session->state.color[2] = packet.color_b;
	session->state.isSmall = (packet.scale_x == GameRules::PLAYER_SMALL_SCALE);

	cmd.ClientID = session->clientId;

	for (auto& [s, other] : _sessions)
	{
		if (s == socket || other.clientId == 0)
			continue;

		::send(s, (char*)&cmd, sizeof(cmd), 0);
		::send(s, (char*)&packet, sizeof(ClientInfoPacket), 0);
	}
}

void ServerManager::RemoveClient(SOCKET socket)
{
	lock_guard<mutex> gard(_mutex);

	Session* session = FindSession(socket);
	if (session == nullptr)
		return;

	PrintClinetInfo(socket, "접속 종료");

	if (session->clientId != 0)
	{
		MYCMD cmd;
		cmd.Code = ENUM::DisConnectClientInfo;
		cmd.Size = 0;
		cmd.ClientID = session->clientId;

		for (auto& [s, other] : _sessions)
		{
			if (s == socket || other.clientId == 0)
				continue;

			::send(s, (char*)&cmd, sizeof(cmd), 0);
		}
	}

	_sessions.erase(socket);
	::closesocket(socket);

	// 게임 중인 플레이어가 모두 나가면 웨이브 종료
	bool anyInGame = false;
	for (auto& [s, other] : _sessions)
		if (other.inGame)
			anyInGame = true;

	if (!anyInGame)
		_playing = false;
}

void ServerManager::GameOver(SOCKET socket)
{
	lock_guard<mutex> guard(_mutex);

	Session* session = FindSession(socket);
	if (session != nullptr)
		session->inGame = false;
}
