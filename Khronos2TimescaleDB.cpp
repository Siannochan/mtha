/***
 * TimeScaleDB format:
 *
 * tags,[tagk1] string,[tagk2] string,...
 * [metric1],[field1],[field2],...
 * [metric2],[field1],[field2],...
 * ...
 *
 * tags,[tagk1]=[tagv1],[tagk2]=[tagv2],...
 * [metric1],[timestamp],[value1],[value2],...
 * ...
 * ...
 */

// Remind that serieskeys in original file have quotes (\").

#include <iostream>
#include <fstream>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include <vector>
#include <sstream>

#define HFMetricOnly true

using namespace std;

const unsigned lineRestriction = 1e9;

unordered_set<string> metricSet, tagkSet, HFMetricSet;
unordered_map<string, unsigned> metricFreqMp;

vector<string> stringSplit(const string& str, char delim)
{
    stringstream ss(str);
    string item;
    vector<string> elems;
    while (getline(ss, item, delim))
    {
        if (!item.empty())
            elems.emplace_back(item);
    }
    return elems;
}

void mkRead(const string& filename)
{
    ifstream infile(filename);
    string sk;
    unsigned lineCnt = 0;
    while(getline(infile, sk))
    {
//        for(auto &i : sk) if(i == ',' || i == '=') i = '_'; // replace delim.
//        for(auto &i : sk) if(i == '.' || i == '-') i = '_'; // replace WTF.
//        for(auto &i : sk) if(i >= '0' && i <= '9') i = '_'; // replace number.
        for(auto &i : sk) if(i >= 'A' && i <= 'Z') i += 'a' - 'A'; // replace UPPERCASE.
        for(auto &i : sk) if((i < 'a' || i > 'z') && i != '\u001D' && i != '\u001E' && i != '\u001F') i = '_'; // replace multiverse!
        sk = sk.substr(1, sk.length() - 2);
        vector<string> splitFirst = stringSplit(sk, '\u001E');

        if(HFMetricOnly && HFMetricSet.find(splitFirst[0]) == HFMetricSet.end()) continue;

        metricSet.insert(splitFirst[0]);
        vector<string> splitSecond = stringSplit(splitFirst[1], '\u001D');
        for(auto &i : splitSecond)
        {
            vector<string> splitThird = stringSplit(i, '\u001F');
            tagkSet.insert(splitThird[0]);
        }
        ++lineCnt;
        if(lineCnt == lineRestriction) break;
    }
    infile.close();
}

void mkWrite(const string& filename)
{
    ofstream outfile(filename);
    outfile << "tags,QAQ string";
//    for(auto &i : tagkSet)
//        outfile << ',' << i << " string";
    outfile << endl;

    for(auto &i : metricSet)
        outfile << i << ",avg,min,max,count" << endl;
    outfile.close();
}

void skRW(const string& infileName, const string& outfileName)
{
    ifstream infile(infileName);
    ofstream outfile(outfileName, ios::app);
    outfile << endl;

    string sk;
    unsigned lineCnt = 0;
    while(getline(infile, sk))
    {
//        for(auto &i : sk) if(i == ',' || i == '=') i = '_'; // replace delim.
//        for(auto &i : sk) if(i == '.' || i == '-') i = '_'; // replace WTF.
//        for(auto &i : sk) if(i >= '0' && i <= '9') i = '_'; // replace number.
        for(auto &i : sk) if(i >= 'A' && i <= 'Z') i += 'a' - 'A'; // replace UPPERCASE.
        for(auto &i : sk) if((i < 'a' || i > 'z') && i != '\u001D' && i != '\u001E' && i != '\u001F') i = '_'; // replace multiverse!
        sk = sk.substr(1, sk.length() - 2);
        vector<string> splitFirst = stringSplit(sk, '\u001E');

        if(HFMetricOnly && HFMetricSet.find(splitFirst[0]) == HFMetricSet.end()) continue;

        vector<string> splitSecond = stringSplit(splitFirst[1], '\u001D');
        outfile << "tags";

        for(auto &i : splitSecond)
        {
            vector<string> splitThird = stringSplit(i, '\u001F');
            outfile << ',' << splitThird[0] << '=' << splitThird[1];
        }
        outfile << endl << splitFirst[0] << ",3376684800000000000,0,0,0,0" << endl;
        ++lineCnt;
        if(lineCnt == lineRestriction) break;
    }
    infile.close(), outfile.close();
}

// ratio: use a integer x between 1 to 100 to express x%.
// for instance, ratio=85 means writing sk from HFMetric to LFMetric until 85% of sk are written, aka P85.
void metricFreqCount(const string& filename, unsigned ratio)
{
    ifstream infile(filename);
    string sk;
    while(getline(infile, sk))
    {
//        for(auto &i : sk) if(i == ',' || i == '=') i = '_'; // replace delim.
//        for(auto &i : sk) if(i == '.' || i == '-') i = '_'; // replace WTF.
//        for(auto &i : sk) if(i >= '0' && i <= '9') i = '_'; // replace number.
        for(auto &i : sk) if(i >= 'A' && i <= 'Z') i += 'a' - 'A'; // replace UPPERCASE.
        for(auto &i : sk) if((i < 'a' || i > 'z') && i != '\u001D' && i != '\u001E' && i != '\u001F') i = '_'; // replace multiverse!
        sk = sk.substr(1, sk.length() - 2);
        string metric = stringSplit(sk, '\u001E')[0];
        auto res = metricFreqMp.find(metric);
        if(res == metricFreqMp.end())
            metricFreqMp.insert(make_pair(metric, 1u));
        else
            ++res->second;
    }
    vector<pair<string, unsigned>> metricFreqVec(metricFreqMp.begin(), metricFreqMp.end());
    sort(metricFreqVec.begin(), metricFreqVec.end(), [=](const pair<string, unsigned>& x, const pair<string, unsigned>& y){
        return x.second > y.second;
    });
    unsigned allMetricCnt = 0, HFMetricCnt = 0;
    for(auto &i : metricFreqVec) allMetricCnt += i.second;
    for(auto &i : metricFreqVec)
    {
        HFMetricCnt += i.second;
        if(HFMetricCnt * 100 > allMetricCnt * ratio) break;
        else HFMetricSet.insert(i.first);
    }
    cout << "All metric count: " << metricFreqVec.size() << " metrics in " << allMetricCnt << " serieskeys." << endl;
    cout << "HF metric count: " << HFMetricSet.size() << " metrics in " << HFMetricCnt << " serieskeys." << endl;
    infile.close();
}

int main()
{
    string infileName = "/home/hst/newData/series-key-tpp-710", outfileName = "series-key-tpp-710-TSDB-opt";

    if(HFMetricOnly) metricFreqCount(infileName, 90);

    // read metric & tagk first then write them.
    mkRead(infileName);
    mkWrite(outfileName);

    // re-read file to change format of each series.
    skRW(infileName, outfileName);


    return 0;
}
