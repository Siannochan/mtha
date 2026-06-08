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

#include <iostream>
#include <fstream>
#include <vector>
#include <sstream>
#include <algorithm>
#include <unordered_set>
using namespace std;

struct Serieskey
{
    string metric;
    vector<string> tags;
};

vector<Serieskey> sk;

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
int main()
{
    string infileName = "/home/hst/TSBS/new1", outfileName = "TSDataInKFormat";
    ifstream infile(infileName);
    ofstream outfile(outfileName);
    ofstream dataPointFile("dataPoint");
    string line1, line2;
    while(getline(infile, line1)) if(line1.length() == 0) break;
    while(getline(infile, line1))
    {
        getline(infile, line2);
        vector<string> tags = stringSplit(line1, ',');
        vector<string> line2Split = stringSplit(line2, ',');
        string metric = line2Split[0];
        Serieskey serieskey;
        serieskey.metric = metric;
        for(int i = 1; i < tags.size(); ++i)
            serieskey.tags.emplace_back(tags[i]);
        sk.emplace_back(serieskey);
        for(int i = 1; i < line2Split.size(); ++i)
        {
            dataPointFile << line2Split[i];
            if(i < line2Split.size() - 1) dataPointFile << ',';
        }
        dataPointFile << endl;
    }

    sort(sk.begin(), sk.end(), [=](Serieskey s1, Serieskey s2){
        return s1.metric < s2.metric;
    });

    unordered_set<string> metricSet;
    for(auto &i : sk)
    {
        metricSet.insert(i.metric);
        outfile << '"' << i.metric << '\u001E';
        for(int j = 0; j < i.tags.size(); ++j)
        {
            vector<string> tagkv = stringSplit(i.tags[j], '=');
            outfile << tagkv[0] << '\u001F' << tagkv[1];
            if(j < i.tags.size() -1) outfile << '\u001D';
        }
        outfile << '"' << endl;
    }
    cout << metricSet.size();
    return 0;
}
