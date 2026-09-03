#include <iostream>
#include <fstream>
#include <unordered_map>
#include <vector>
#include <cstring>
#include <chrono>

using namespace std;

const int LEN = 10000;
const unsigned int BLOCK_SIZE = 1000;

void postingGen(const string& filename)
{
    ifstream infile(filename);
    char sk[LEN]{0}, metric[LEN]{0}, tagk[LEN]{0}, tagv[LEN]{0};
    unordered_map<string, vector<unsigned>> posting;
    vector<pair<string, pair<unsigned, unsigned>>> metricRange;

    unsigned skCnt = 0;
    string lastMetric = "Siannodel";
    ofstream blockFile("serieskey/block0");

    while(infile.getline(sk, LEN -1))
    {
        if(skCnt != 0 && (skCnt / BLOCK_SIZE) != ((skCnt - 1)/ BLOCK_SIZE))
        {
            blockFile.close();
            blockFile.open("serieskey/block" + to_string(skCnt / BLOCK_SIZE));
            cout << skCnt / BLOCK_SIZE << endl;
        }
        blockFile << sk << endl;
        skCnt++;

        unsigned i;
        // parse metric
        for(i = 1; sk[i] != '\u001E'; ++i)
        {
            metric[i-1] = sk[i];
        }
        metric[i-1] = '\0';

        if(metric != lastMetric)
        {
            if(lastMetric != "Siannodel")
            {
                unsigned l_val = metricRange.empty() ? 1 : metricRange.back().second.second + 1;
                metricRange.emplace_back(make_pair(lastMetric, make_pair(l_val, skCnt - 1)));
            }
            lastMetric = metric;
        }

        // parse tag‑key‑value
        bool now_tagk = true;
        unsigned j = 0;
        for(++i;; ++i)
        {
            if(sk[i] == '\u001D' || sk[i+1] == '\0')
            {
                tagv[j] = '\0';
                string tagk_str(tagk);
                string tagv_str(tagv);
                string key = tagk_str + "\u001F" + tagv_str;
                auto it = posting.find(key);
                if(it == posting.end())
                {
                    vector<unsigned> vec;
                    vec.push_back(skCnt);
                    posting.insert(make_pair(key, vec));
                }
                else
                {
                    it->second.push_back(skCnt);
                }
                if(sk[i+1] == '\0')
                    break;
                now_tagk = true;
                j = 0;
                continue;
            }
            if(sk[i] == '\u001F')
            {
                now_tagk = false;
                tagk[j] = '\0';
                j = 0;
                continue;
            }
            if(now_tagk)
                tagk[j++] = sk[i];
            else
                tagv[j++] = sk[i];
        }
    }
    infile.close();
    blockFile.close();

    vector<pair<string, unsigned long long>> tagkv2offset;
    unsigned long long allLength = 0;
    for(auto& entry : posting)
    {
        allLength += entry.second.size();
    }
    cout << posting.size() << endl;
    cout << allLength / posting.size() << endl;

    ofstream outfile("originPosting", ios::out | ios::binary);
    for(auto& entry : posting)
    {
        tagkv2offset.emplace_back(make_pair(entry.first, outfile.tellp()));
        unsigned siz = static_cast<unsigned>(entry.second.size());
        outfile.write(reinterpret_cast<const char*>(&siz), sizeof(unsigned));
        for(auto num : entry.second)
        {
            outfile.write(reinterpret_cast<const char*>(&num), sizeof(unsigned));
        }
    }
    outfile.close();

    outfile.open("tagkvMp");
    for(auto& entry : tagkv2offset)
    {
        outfile << entry.first << '\n' << entry.second << '\n';
    }
    outfile.close();

    outfile.open("metricInfo");
    for(auto& entry : metricRange)
    {
        outfile << entry.first << ' ' << entry.second.first << ' ' << entry.second.second << '\n';
    }
    outfile.close();
}

int main()
{
    auto t0 = chrono::system_clock::now();
    postingGen("../TimescaleDB/TSDataInKFormat");
    auto t1 = chrono::system_clock::now();
    auto cost = chrono::duration_cast<chrono::microseconds>(t1 - t0);
    cout << static_cast<double>(cost.count()) * chrono::microseconds::period::num << endl;
    return 0;
}
