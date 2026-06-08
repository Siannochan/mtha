#include <iostream>
#include <fstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <cstring>
#include <chrono>
using namespace std;

string queryMetric, tagk, tagv;
vector<pair<string, string>> tagsVec;
ofstream outfile;
vector<pair<string, string>> tmp;

void dfs(unsigned now)
{
    if(now == tagsVec.size())
    {
        if(tmp.size() <= 1) return;
        outfile << queryMetric << ' ' << tmp.size();
        for(auto &i : tmp)
            outfile << ' ' << i.first << ' ' << i.second;
        outfile << endl;
        return;
    }

    tmp.emplace_back(tagsVec[now]);
    dfs(now + 1);
    tmp.pop_back();
    dfs(now + 1);
}

void readQuery(const string& filename)
{
    ifstream OKQueryFile("OKQueries");
    outfile.open("generatedQueries");
    unordered_set<unsigned> OKQuerySet;
    unsigned queryNum;
    while(OKQueryFile >> queryNum) OKQuerySet.insert(queryNum);
    OKQueryFile.close();

    unsigned tagsCount;
    ifstream infile(filename);

    unsigned queryCount = 0;
    while(infile >> queryMetric)
    {
        tagsVec.clear();
        infile >> tagsCount;
        while(tagsCount--)
        {
            infile >> tagk >> tagv;
            tagsVec.emplace_back(make_pair(tagk, tagv));
        }
        ++queryCount;

        // which means this query returns at least one result and needs to be used.
        if(OKQuerySet.find(queryCount) != OKQuerySet.end()) dfs(0);
    }
    infile.close();
    outfile.close();
}

int main()
{
    readQuery("../Recall/Queries");
    return 0;
}
