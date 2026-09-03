#include <iostream>
#include <fstream>
#include <unordered_map>
#include <algorithm>
#include <queue>
#include <sstream>
#include <chrono>
#include "recall.h"
#include "fstlibModified.h"

using namespace std;

vector<fst::map<uint32_t>> fstMp;
unsigned nHFTCnt{0}, nHFMCnt{0}, qTCnt{0}, attrTCnt{0};
bool outputFlag{false};

chrono::microseconds forwardIndexDuration{0};
chrono::microseconds invertedIndexDuration{0};
chrono::microseconds IODuration{0};
chrono::microseconds filterDuration{0};
chrono::microseconds singleDuration[5000]{};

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

void nonHighFreqMetricRecallProcess()
{
    cout << "「未完成」だって何度でも言うんだ！" << endl;
    ++nHFMCnt;
}

void recallProcess()
{
    auto metricIter = dataModelRange.find(queryMetric);
    if(metricIter == dataModelRange.end())
    {
        nonHighFreqMetricRecallProcess();
        return;
    }
    auto l = metricIter->second.first;
    auto r = metricIter->second.second;

    vector<pair<string, string>> attrTagkv;
    vector<pair<string, string>> nonHighFreqTagkv;
    vector<unsigned> groupsId;
    vector<pair<unsigned, int>> originalPostings;

    for(unsigned i = 0; i < queryTagkv.size(); ++i)
    {
        auto t0 = chrono::system_clock::now();
        auto fstIter = tagk2FSTid.find(queryTagkv[i].first);
        auto t1 = chrono::system_clock::now();
        forwardIndexDuration += chrono::duration_cast<chrono::microseconds>(t1 - t0);
        singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t1 - t0);

        if(fstIter != tagk2FSTid.end())
        {
            auto t2 = chrono::system_clock::now();
            unsigned postingOffset;
            auto& fstMap = fstMp[fstIter->second];

            if(!fstMap.contains(queryTagkv[i].second))
            {
                if(!fstMap.contains("\u001E"))
                {
                    continue;
                }
                postingOffset = fstMap["\u001E"];
                nonHighFreqTagkv.emplace_back(queryTagkv[i]);
            }
            else
            {
                postingOffset = fstMap[queryTagkv[i].second];
            }
            auto t3 = chrono::system_clock::now();
            forwardIndexDuration += chrono::duration_cast<chrono::microseconds>(t3 - t2);
            singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t3 - t2);

            auto t4 = chrono::system_clock::now();
            ifstream postingFile("../DataModel/postings", ios::in|ios::binary);
            postingFile.seekg(postingOffset);

            unsigned siz{0}, num{0};
            postingFile.read(reinterpret_cast<char*>(&siz), sizeof(unsigned));

            for(auto& entry : originalPostings)
            {
                if(entry.second == 1)
                    entry.second = 0;
            }

            unsigned pos = 0;
            for(unsigned k = 0; k < siz; k++)
            {
                postingFile.read(reinterpret_cast<char*>(&num), sizeof(unsigned));
                if(i == 0 && l <= num && num <= r)
                {
                    originalPostings.emplace_back(make_pair(num, 1));
                }
                else if(i != 0)
                {
                    if(pos >= originalPostings.size())
                        continue;
                    while(pos < originalPostings.size() - 1 && originalPostings[pos].first < num)
                    {
                        originalPostings[pos++].second = -1; // お前はもう死んでいる。
                    }
                    if(pos < originalPostings.size() -1 &&
                        originalPostings[pos].first == num && originalPostings[pos].second == 0)
                    {
                        originalPostings[pos++].second = 1;
                    }
                    if(siz == 0)
                    {
                        while(pos < originalPostings.size())
                            originalPostings[pos++].second = -1;
                    }
                }
            }
            postingFile.close();
            auto t5 = chrono::system_clock::now();
            invertedIndexDuration += chrono::duration_cast<chrono::microseconds>(t5 - t4);
            singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t5 - t4);
        }
        else
        {
            attrTagkv.emplace_back(queryTagkv[i]);
        }
    }

    if(attrTagkv.size() == queryTagkv.size())
    {
        cout << "不幸だー!!" << endl;
        for(unsigned i = l; i <= r; ++i)
        {
            groupsId.emplace_back(i);
        }
    }
    else
    {
        for(auto& entry : originalPostings)
        {
            if(entry.second == 1)
                groupsId.emplace_back(entry.first);
        }
    }

    ofstream resFile("groupsIdResult", ios::app);
    resFile << groupsId.size() << ' ';
    for(auto gid : groupsId)
    {
        resFile << gid << ' ';
    }
    resFile << endl;
    resFile.close();

    return;

    ofstream outfile("queryResult/queryResult" + to_string(queryCount));
    if(attrTagkv.empty() && nonHighFreqTagkv.empty())
    {
        for(auto groupId : groupsId)
        {
            ifstream infile("../DataModel/Groups/group" + to_string(groupId));
            unsigned tagkListId;
            string sk;
            vector<pair<string, string>> tarTagkvs;
            vector<string> tmpTarTagkvs;

            auto t_io0 = chrono::system_clock::now();
            infile >> sk;
            auto t_io1 = chrono::system_clock::now();
            IODuration += chrono::duration_cast<chrono::microseconds>(t_io1 - t_io0);
            singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t_io1 - t_io0);

            tmpTarTagkvs = stringSplit(sk, '\u001D');
            for(auto& s : tmpTarTagkvs)
            {
                vector<string> parts = stringSplit(s, '\u001F');
                tarTagkvs.emplace_back(make_pair(parts[0], parts[1]));
            }

            while(infile >> tagkListId)
            {
                sk = queryMetric + '\u001E';
                vector<string> tagvs;
                string tagvString;

                auto t_io2 = chrono::system_clock::now();
                infile >> tagvString;
                auto t_io3 = chrono::system_clock::now();
                IODuration += chrono::duration_cast<chrono::microseconds>(t_io3 - t_io2);
                singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t_io3 - t_io2);

                tagvs = stringSplit(tagvString, '\u001F');
                vector<string>& tagkList = tagkLists[tagkListId];

                unsigned tarTagsPos = 0;
                unsigned tagvPos = 0;
                for(size_t idx = 0; idx < tagkList.size(); idx++)
                {
                    if(idx != 0)
                        sk += '\u001D';
                    sk += tagkList[idx] + '\u001F';
                    if(tarTagsPos < tarTagkvs.size()
                        && tagkList[idx] == tarTagkvs[tarTagsPos].first
                        && tarTagkvs[tarTagsPos].second != "\u001E")
                    {
                        sk += tarTagkvs[tarTagsPos++].second;
                    }
                    else
                    {
                        sk += tagvs[tagvPos++];
                    }
                }
                outfile << sk << endl;
                outputFlag = true;
            }
            infile.close();
        }
    }
    else
    {
        cout << "QAQ" << endl;
        for(auto groupId : groupsId)
        {
            ifstream infile("../DataModel/Groups/group" + to_string(groupId));
            unsigned tagkListId;
            string sk;
            vector<pair<string, string>> tarTagkvs;
            vector<string> tmpTarTagkvs;

            auto t_io0 = chrono::system_clock::now();
            infile >> sk;
            auto t_io1 = chrono::system_clock::now();
            IODuration += chrono::duration_cast<chrono::microseconds>(t_io1 - t_io0);
            singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t_io1 - t_io0);

            tmpTarTagkvs = stringSplit(sk, '\u001D');
            for(auto& s : tmpTarTagkvs)
            {
                vector<string> parts = stringSplit(s, '\u001F');
                tarTagkvs.emplace_back(make_pair(parts[0], parts[1]));
            }

            while(infile >> tagkListId)
            {
                unsigned attrTagsHitCount = 0;
                unsigned nHFTagvHitCount = 0;
                sk = queryMetric + '\u001E';
                vector<string> tagvs;
                string tagvString;

                auto t_io2 = chrono::system_clock::now();
                infile >> tagvString;
                auto t_io3 = chrono::system_clock::now();
                IODuration += chrono::duration_cast<chrono::microseconds>(t_io3 - t_io2);
                singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t_io3 - t_io2);

                tagvs = stringSplit(tagvString, '\u001F');
                vector<string>& tagkList = tagkLists[tagkListId];

                unsigned tarTagsPos = 0;
                unsigned tagvPos = 0;
                auto t_filter0 = chrono::system_clock::now();
                for(size_t idx = 0; idx < tagkList.size(); idx++)
                {
                    if(idx != 0)
                        sk += '\u001D';
                    sk += tagkList[idx] + '\u001F';
                    string tagv;
                    if(tarTagsPos < tarTagkvs.size()
                        && tagkList[idx] == tarTagkvs[tarTagsPos].first
                        && tarTagkvs[tarTagsPos].second != "\u001E")
                    {
                        tagv = tarTagkvs[tarTagsPos++].second;
                        sk += tagv;
                    }
                    else
                    {
                        tagv = tagvs[tagvPos++];
                        sk += tagv;
                        if(tarTagsPos < tarTagkvs.size()
                            && tagkList[idx] == tarTagkvs[tarTagsPos].first
                            && tarTagkvs[tarTagsPos].second == "\u001E")
                        {
                            tarTagsPos++;
                        }
                    }

                    for(auto& kv : attrTagkv)
                    {
                        if(kv.first == tagkList[idx] && kv.second == tagv)
                        {
                            attrTagsHitCount++;
                            break;
                        }
                    }
                    for(auto& kv : nonHighFreqTagkv)
                    {
                        if(kv.first == tagkList[idx] && kv.second == tagv)
                        {
                            nHFTagvHitCount++;
                            break;
                        }
                    }
                }
                auto t_filter1 = chrono::system_clock::now();
                filterDuration += chrono::duration_cast<chrono::microseconds>(t_filter1 - t_filter0);
                singleDuration[queryCount] += chrono::duration_cast<chrono::microseconds>(t_filter1 - t_filter0);

                if(attrTagsHitCount == attrTagkv.size() && nHFTagvHitCount == nonHighFreqTagkv.size())
                {
                    outfile << sk << endl;
                    outputFlag = true;
                }
            }
            infile.close();
        }
    }
    outfile.close();
}

void latencyStatistics()
{
    sort(singleDuration + 1, singleDuration + queryCount + 1);
    for(unsigned i = 1; i <= queryCount; ++i)
    {
        cout << i << "th query time cost: "
             << static_cast<double>(singleDuration[i].count()) * chrono::microseconds::period::num
             << endl;
    }
}

void readQuery(const string& filename)
{
    ifstream infile(filename);
    unsigned tagsCount;
    string tagk, tagv;

    while(infile >> queryMetric)
    {
        cout << queryCount << endl;
        infile >> tagsCount;
        queryTagkv.clear();
        while(tagsCount--)
        {
            infile >> tagk >> tagv;
            queryTagkv.emplace_back(make_pair(tagk, tagv));
        }
        ++queryCount;
        outputFlag = false;
        recallProcess();
    }
    infile.close();
}

void readInfo()
{
    for(unsigned i = 0;; ++i)
    {
        ifstream infile("../DataModel/FST/fst" + to_string(i), ios::in | ios::binary | ios::ate);
        if(!infile.is_open())
            break;
        auto file_len = static_cast<int>(infile.tellg());
        infile.seekg(0, ios::beg);
        char* tmp_str = new char[file_len];
        infile.read(tmp_str, file_len);
        infile.close();
        fst::map<uint32_t> mp(tmp_str, file_len);
        fstMp.emplace_back(mp);
        delete[] tmp_str;
    }

    ifstream dmInfo("../DataModel/dataModelInfo");
    string metric;
    unsigned l, r;
    while(dmInfo >> metric)
    {
        dmInfo >> l >> r;
        dataModelRange.insert(make_pair(metric, make_pair(l, r)));
    }
    dmInfo.close();

    ifstream tagkArt("../DataModel/tagkArt");
    string tagk;
    unsigned FSTid;
    while(tagkArt >> tagk)
    {
        tagkArt >> FSTid;
        tagk2FSTid.insert(make_pair(tagk, FSTid));
    }
    tagkArt.close();

    ifstream tagkListFile("../DataModel/tagkListDict");
    string tagkList;
    while(getline(tagkListFile, tagkList))
    {
        tagkLists.emplace_back(stringSplit(tagkList, '\u001F'));
    }
    tagkListFile.close();
}

int main()
{
    ofstream resFile("groupsIdResult");
    resFile.close();

    readInfo();
    readQuery("Queries");

    cout << nHFTCnt << ' ' << nHFMCnt << ' ' << qTCnt << ' ' << attrTCnt << endl;
    cout << "Forward index time cost: "
         << static_cast<double>(forwardIndexDuration.count()) * chrono::microseconds::period::num << endl;
    cout << "Inverted index time cost: "
         << static_cast<double>(invertedIndexDuration.count()) * chrono::microseconds::period::num << endl;
    cout << "IO time cost: "
         << static_cast<double>(IODuration.count()) * chrono::microseconds::period::num << endl;
    cout << "Filter time cost: "
         << static_cast<double>(filterDuration.count()) * chrono::microseconds::period::num << endl;

    latencyStatistics();
    return 0;
}
