#pragma once

class EventBase
{
public:
	virtual ~EventBase() = default;
};

class EventPosition : public EventBase
{
public:
	EventPosition(int x, int y) :X(x), Y(y) {}
	int X;
	int Y;
};

class EventKeyPress : public EventBase
{
public:
	EventKeyPress(char key) :Key(key) {}
	char Key;
};