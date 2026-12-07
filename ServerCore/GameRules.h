#pragma once

/****************************************************************************
*    GameRules : 서버/클라이언트 공용 게임 규칙 (OpenGL 의존 없음)
*    - 벽 이동 상수, 웨이브 타이밍
*    - 웨이브별 "부딪힐 수 있는 칸" 계산 (기존 Wall::makeWall 의 emptyIdx 계산과 동일)
*    - 충돌 판정 (기존 Client main.cpp wallUpdate() 의 판정과 동일)
*    서버는 이 규칙으로 직접 충돌을 판정하고, 클라이언트는 결과만 받아서 표시한다.
*****************************************************************************/

#include <vector>
#include <chrono>

namespace GameRules
{
	constexpr int MAX_PLAYER = 3;
	constexpr int MAX_HP = 3;		 // 공유 HP (충돌 횟수가 MAX_HP 가 되면 게임오버)
	constexpr int LAST_WAVE = 30;	 // cur_idx == 30 이면 승리
	constexpr int RANDOM_ROWS = 36;
	constexpr int RANDOM_COLS = 3;

	// 벽 (Cube::moveCube / Cube::moveFinal)
	constexpr float WALL_SPEED = 0.7f;	 // 초당 z 이동량
	constexpr float WALL_JUDGE_Z = 1.25f; // 이 지점을 지날 때 충돌 판정
	constexpr float WALL_END_Z = 1.7f;	 // 벽이 끝까지 도착하는 지점

	// 맨 아랫줄 칸 / 플레이어 크기
	constexpr float CELL_LEFT = -0.5f;
	constexpr float CELL_WIDTH = 0.3333f;
	constexpr float PLAYER_WIDTH = 0.13f;
	constexpr float PLAYER_SMALL_SCALE = 0.5f; // Player::changeSize 후 scale.x

	// true : 한 웨이브에 몇 명이 맞든 HP 1 감소 / false : 맞은 인원 수만큼 감소 (기존 규칙)
	constexpr bool DAMAGE_ONCE_PER_WAVE = false;

	// 웨이브 간격 = 벽이 끝까지 가는 시간, 판정 시점 = 벽이 판정 지점에 오는 시간
	constexpr auto WAVE_INTERVAL = std::chrono::milliseconds(static_cast<int>(WALL_END_Z / WALL_SPEED * 1000));
	constexpr auto JUDGE_DELAY = std::chrono::milliseconds(static_cast<int>(WALL_JUDGE_Z / WALL_SPEED * 1000));
	constexpr auto JUDGE_MARGIN = std::chrono::milliseconds(0); // 원격 플레이 시 위치 패킷 지연 보정용 여유

	// 시작 x 위치 (ID 별로 겹치지 않게)
	inline float StartPosX(int clientId)
	{
		return -0.15f + 0.15f * (clientId - 1);
	}

	inline int StageOf(int curIdx)
	{
		return curIdx / 10; // 0 : 1스테이지, 1 : 2스테이지, 2 : 3스테이지
	}

	// 맨 아랫줄에서 부딪힐 수 있는 칸
	// type - 1스테이지 : 0 / 2스테이지 : 벽 색 (0 R, 1 G, 2 B) / 3스테이지 : 0 낮은 칸, 1 높은 칸
	struct Cell
	{
		int type;
		int col;
	};

	// 기존 Wall::makeWall 의 emptyIdx 계산을 그대로 옮김 (i == 0 줄만 해당)
	inline std::vector<Cell> ComputeBlockedCells(const int randomNum[RANDOM_ROWS][RANDOM_COLS], int curIdx)
	{
		std::vector<Cell> cells;
		if (curIdx < 0 || curIdx >= LAST_WAVE)
			return cells;

		const int* row = randomNum[curIdx];
		const int stage = StageOf(curIdx);

		for (int j = 0; j < 3; ++j)
		{
			if (stage == 0) // 1스테이지 : 짝수면 빈 칸
			{
				if (row[j] % 2 == 0)
					continue;

				// 세 칸이 모두 막히면 0번 칸을 비움
				if (j == 2 && row[0] % 2 != 0 && row[1] % 2 != 0)
					cells.erase(cells.begin());

				cells.push_back({ 0, j });
			}
			else if (stage == 1) // 2스테이지 : 칸 색
			{
				cells.push_back({ row[j] % 3, j });
			}
			else // 3스테이지 : 짝수면 낮은 칸
			{
				if (row[j] % 2 == 0)
				{
					cells.push_back({ 0, j });
					continue;
				}

				// 세 칸이 모두 높으면 0번 칸을 낮춤 (기존 코드와 동일하게 목록에서는 제외됨)
				if (j == 2 && row[0] % 2 != 0 && row[1] % 2 != 0)
					cells.erase(cells.begin());

				cells.push_back({ 1, j });
			}
		}
		return cells;
	}

	inline bool IsOverlap(float posX, int col)
	{
		const float left = col * CELL_WIDTH + CELL_LEFT;
		const float right = col * CELL_WIDTH + CELL_WIDTH + CELL_LEFT;

		return (posX >= left && posX + PLAYER_WIDTH <= right)
			|| (posX + PLAYER_WIDTH > left && posX < right);
	}

	// 기존 wallUpdate() 의 스테이지별 충돌 규칙
	inline bool IsHit(const std::vector<Cell>& cells, int curIdx, float posX, const float color[3], bool isSmall)
	{
		const int stage = StageOf(curIdx);

		for (const Cell& cell : cells)
		{
			if (!IsOverlap(posX, cell.col))
				continue;

			if (stage == 0)
				return true;

			if (stage == 1)
			{
				bool sameColor = (color[0] == 1.f && cell.type == 0)
					|| (color[1] == 1.f && cell.type == 1)
					|| (color[2] == 1.f && cell.type == 2);
				if (!sameColor)
					return true;
			}
			else if (stage == 2)
			{
				if ((cell.type == 0 && !isSmall) || cell.type == 1)
					return true;
			}
		}
		return false;
	}
}
