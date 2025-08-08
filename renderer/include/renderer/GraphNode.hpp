#pragma once

#include <string>
#include <vector>
#include <functional>


namespace renderer
{
	class GraphNode
	{
	public:
		GraphNode(const std::string& name, std::function<void()> callback)
			: name_(name), callback_(callback) 
		{}

		void useResource(int resource)
		{
			resources_.push_back(resource);
		}

		void execute()
		{
			if (callback_)
			{
				callback_();
			}
		}

		// Getters
		std::string getName() { return name_; }

	private:
		std::string name_;
		std::vector<int> resources_;
		std::function<void()> callback_;
	};
}
